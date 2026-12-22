#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "haylen/audio/Audio.hpp"
#include "haylen/audio/DecoderClient.hpp"
#include "haylen/audio/DecoderProvider.hpp"
#include "haylen/audio/DecodersClient.hpp"
#include "haylen/audio/LiveStream.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/audio/MixerValues.hpp"
#include "haylen/audio/PanSpatializer.hpp"
#include "haylen/audio/SoundClient.hpp"
#include "haylen/audio/SoundProvider.hpp"
#include "haylen/audio/SoundStreamClient.hpp"
#include "haylen/audio/SoundStreamProvider.hpp"
#include "haylen/audio/SpatializerClient.hpp"
#include "haylen/audio/SpatializerProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/io/MemoryReader.hpp"
#include "haylen/io/PackageReaderClient.hpp"
#include "haylen/platform/AudioStream.hpp"
#include "io/LentPackageReader.hpp"
#include "support/EngineFixture.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::audio {

// The mixer of an app answers plugins of any language through `haylen.audio.Mixer`, and the decoders that plugins add through `haylen.audio.Decoders` read their files while their owners last, as a plugin that plays a synthesizer or decodes a format of its own does.
class MixerServiceTest : public ::testing::Test {
  protected:
    static constexpr std::uint32_t kRate = 48000;
    static constexpr std::uint64_t kFrames = 4800;

    // A stream of a plugin that holds a quiet tone, which ends itself when the mixer releases it.
    class Tone final : public SoundStreamProvider {
      public:
        [[nodiscard]] SoundStreamClient::Format getFormat() noexcept override {
            return {.sampleRate = kRate, .channels = 1, .frames = kFrames, .next = nullptr};
        }

        [[nodiscard]] std::uint64_t read(varn_dataview* target) override {
            const varn::dataview::DataView view = varn::dataview::DataView::share(target);
            const std::span<float> samples(reinterpret_cast<float*>(view.data()), view.size() / sizeof(float));
            const auto count = static_cast<std::size_t>(std::min<std::uint64_t>(samples.size(), kFrames - position));
            std::fill_n(samples.begin(), count, 0.25F);
            position += count;
            return count;
        }

        void seek(std::uint64_t frame) override {
            if (frame > kFrames) {
                throw core::ContractError(HAYLEN_RESULT_INVALID, "The frame lies beyond the end of the tone.");
            }

            position = frame;
        }

        void release() noexcept override {
            delete this;
        }

      private:
        std::uint64_t position = 0;
    };

    // A sound of a plugin that counts the references that the engine keeps of it.
    class ToneSound final : public SoundProvider {
      public:
        [[nodiscard]] SoundClient::Info getInfo() noexcept override {
            return {.sampleRate = kRate, .channels = 1, .frames = kFrames, .streamed = true, .next = nullptr};
        }

        [[nodiscard]] SoundStreamClient open() override {
            return (new Tone())->getClient();
        }

        [[nodiscard]] SoundClient share() noexcept override {
            ++references;
            return getClient();
        }

        void release() noexcept override {
            --references;
        }

        int references = 0;
    };

    // A decoder of a plugin that reads the files that start with `BEEP` as its tone.
    class BeepDecoder final : public DecoderProvider {
      public:
        void listExtensions(HaylenSink extensions) noexcept override {
            const HaylenAudioDecoderExtension extension = DecoderClient::Extension::toC({.text = ".beep", .next = nullptr});
            extensions.write(extensions.user, &extension);
        }

        [[nodiscard]] bool recognizes(io::PackageReaderClient file) override {
            std::vector<std::uint8_t> head(4);
            const varn::dataview::DataView view = varn::dataview::DataView::wrap(head.data(), head.size(), {});
            return file.read(0, view.handle()) == head.size() && std::string(head.begin(), head.end()) == "BEEP";
        }

        [[nodiscard]] SoundStreamClient open(io::PackageReaderClient file) override {
            file.release();
            return (new Tone())->getClient();
        }
    };

    // A spatializer of a plugin that sends every voice to the left.
    class LeftSpatializer final : public SpatializerProvider {
      public:
        [[nodiscard]] SpatializerClient::SpatialMix spatialize(const SpatializerClient::Listener&, const SpatializerClient::Emitter&, math::Vec3, const SpatializerClient::Spatialization&) override {
            return {.gain = 1.0F, .pan = -1.0F, .pitch = 1.0F, .highGain = 1.0F, .azimuth = 0.0F, .spread = 0.0F, .elevation = 0.0F, .distance = 1.0F, .next = nullptr};
        }
    };

    MixerServiceTest() {
        fixture.frames(1);
        mixer = find<MixerClient>();
        decoders = find<DecodersClient>();
        lifetimes = find<core::LifetimesClient>();
    }

    template <typename Client> [[nodiscard]] Client find() {
        return Client(fixture.engine().findObject(core::Names::intern(Client::kName)));
    }

    [[nodiscard]] Mixer& getMixer() {
        return fixture.engine().getService<Audio>().getMixer();
    }

    // Mixes a block on this thread, as the audio device would, and returns its loudest sample.
    [[nodiscard]] float renderPeak() {
        std::vector<float> block(512 * getMixer().getChannels());
        getMixer().render(block);
        float peak = 0.0F;
        for (const float sample : block) {
            peak = std::max(peak, std::fabs(sample));
        }

        return peak;
    }

    [[nodiscard]] static HaylenResult resultOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    }

    // The objects of plugins outlive the engine, which may hold them until it stops.
    ToneSound sound;
    BeepDecoder beep;
    LeftSpatializer left;
    test::EngineFixture fixture;
    MixerClient mixer;
    DecodersClient decoders;
    core::LifetimesClient lifetimes;
};

TEST_F(MixerServiceTest, PlaysASoundOfAPluginAsOneSoundOfTheEngine) {
    const MixerClient::PlayOptions options{.bus = mixer.findBus("sfx"), .volume = 1.0F, .pitch = 1.0F, .loop = true};
    const HaylenHandle first = mixer.play(sound.getClient(), options);
    EXPECT_TRUE(getMixer().isActive(first));
    EXPECT_EQ(sound.references, 1);

    mixer.setVolume(first, 0.5F);
    EXPECT_EQ(getMixer().getVolume(first), 0.5F);
    mixer.setLimit(sound.getClient(), {.voices = 1, .cooldown = 0.0F, .steal = MixerClient::Steal::Oldest, .next = nullptr});
    EXPECT_EQ(mixer.getLimit(sound.getClient()).voices, 1U);

    const HaylenHandle second = mixer.play(sound.getClient(), options);
    EXPECT_TRUE(getMixer().isActive(second));
    EXPECT_FALSE(mixer.isActive(first));
    EXPECT_EQ(sound.references, 1);
    mixer.stopAll(0.0F);
}

TEST_F(MixerServiceTest, RefusesTheValuesThatTheMixerCannotTake) {
    MixerClient::PlayOptions options{.bus = mixer.findBus("sfx"), .volume = 1.0F, .pitch = 1.0F};
    options.priority = 256;
    EXPECT_EQ(resultOf([&] { (void)mixer.play(sound.getClient(), options); }), HAYLEN_RESULT_INVALID);

    options.priority = 0;
    options.volume = -1.0F;
    EXPECT_EQ(resultOf([&] { (void)mixer.play(sound.getClient(), options); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { mixer.setBusVolume(0, 1.0F, 0.0F); }), HAYLEN_RESULT_STALE);
    EXPECT_EQ(mixer.findBus("missing"), 0U);
}

TEST_F(MixerServiceTest, OpensTheFilesOfADecoderOfAPluginWhileItsOwnerLasts) {
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    (void)decoders.add(beep.getClient(), owner);

    const auto file = std::make_shared<const std::vector<std::uint8_t>>(std::vector<std::uint8_t>{'B', 'E', 'E', 'P', 0, 0, 0, 0});
    const SoundStreamClient stream = decoders.open(io::LentPackageReader::lend(std::make_shared<io::MemoryReader>(file)));
    EXPECT_EQ(stream.getFormat().frames, kFrames);
    stream.release();

    lifetimes.end(owner);
    EXPECT_EQ(resultOf([&] { (void)decoders.open(io::LentPackageReader::lend(std::make_shared<io::MemoryReader>(file))); }), HAYLEN_RESULT_UNSUPPORTED);
}

TEST_F(MixerServiceTest, GivesTheVoicesBackToTheSpatializerOfTheEngineAsTheOwnerOfAPluginOneEnds) {
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    mixer.setSpatializer(left.getClient(), owner);
    EXPECT_EQ(std::dynamic_pointer_cast<PanSpatializer>(getMixer().getSpatializer()), nullptr);

    lifetimes.end(owner);
    EXPECT_NE(std::dynamic_pointer_cast<PanSpatializer>(getMixer().getSpatializer()), nullptr);
}

// A live stream of the engine plays as it is, and a live stream of a plugin reaches its voice through the frames that the mixer moves for it in every frame.
TEST_F(MixerServiceTest, PlaysTheLiveStreamsOfTheEngineAndOfPlugins) {
    const MixerClient::PlayOptions options = MixerValues::makePlayOptions(mixer.findBus("sfx"));
    auto ring = std::make_shared<platform::AudioStream>(kRate, 1, platform::AudioStream::Format::Float32, kFrames);
    const std::vector<float> samples(kFrames, 0.25F);
    ASSERT_EQ(ring->push(std::span<const float>(samples)), kFrames);
    const HaylenHandle own = mixer.playStream(LiveStream::lend(ring), options);
    EXPECT_GT(renderPeak(), 0.0F);
    mixer.stop(own, 0.0F);

    const HaylenHandle foreign = mixer.playStream((new Tone())->getClient(), options);
    fixture.frames(1);
    EXPECT_TRUE(getMixer().isActive(foreign));
    EXPECT_GT(renderPeak(), 0.0F);
    mixer.stopAll(0.0F);
}

} // namespace haylen::audio
