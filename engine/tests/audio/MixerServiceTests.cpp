#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "haylen/audio/Audio.hpp"
#include "haylen/audio/DecoderClient.hpp"
#include "haylen/audio/DecoderProvider.hpp"
#include "haylen/audio/DecodersClient.hpp"
#include "haylen/audio/Effect.hpp"
#include "haylen/audio/EffectObject.hpp"
#include "haylen/audio/Gain.hpp"
#include "haylen/audio/HrtfSet.hpp"
#include "haylen/audio/LiveStream.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/audio/MixerValues.hpp"
#include "haylen/audio/PanSpatializer.hpp"
#include "haylen/audio/SoundClient.hpp"
#include "haylen/audio/SoundObject.hpp"
#include "haylen/audio/SoundProvider.hpp"
#include "haylen/audio/SoundStreamClient.hpp"
#include "haylen/audio/SoundStreamProvider.hpp"
#include "haylen/audio/SpatializerClient.hpp"
#include "haylen/audio/SpatializerProvider.hpp"
#include "haylen/audio/Tap.hpp"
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
            if (reading) {
                std::exchange(reading, {})();
            }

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

        // Runs once as the stream is read first.
        std::function<void()> reading;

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

        [[nodiscard]] SoundClient share() override {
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

    // Plays frames of the app, whose mixer mixes the time that they take, and returns the loudest sample that a tap heard.
    [[nodiscard]] float hearPeak(int frames) {
        const std::shared_ptr<Tap> tap = getMixer().tapMaster(getMixer().getSampleRate());
        fixture.frames(frames);
        std::vector<float> heard(tap->getAvailableFrames() * tap->getChannels());
        static_cast<void>(tap->read(heard));
        tap->close();

        float peak = 0.0F;
        for (const float sample : heard) {
            peak = std::max(peak, std::fabs(sample));
        }

        return peak;
    }

    // Keeps the effects of the engine that the mixer writes into a sink.
    static void collectEffect(void* user, const void* item) noexcept {
        const MixerClient::EffectEntry entry = MixerClient::EffectEntry::fromC(*static_cast<const HaylenAudioMixerEffectEntry*>(item));
        static_cast<std::vector<std::shared_ptr<Effect>>*>(user)->push_back(EffectObject::find(entry.effect));
    }

    [[nodiscard]] std::vector<std::shared_ptr<Effect>> listBusEffects(HaylenHandle bus) const {
        std::vector<std::shared_ptr<Effect>> effects;
        effects.reserve(4);
        mixer.listBusEffects(bus, HaylenSink{.write = &MixerServiceTest::collectEffect, .user = &effects});
        return effects;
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
    EXPECT_EQ(resultOf([&] { static_cast<void>(mixer.play(sound.getClient(), options)); }), HAYLEN_RESULT_INVALID);

    options.priority = 0;
    options.volume = std::numeric_limits<float>::quiet_NaN();
    EXPECT_EQ(resultOf([&] { static_cast<void>(mixer.play(sound.getClient(), options)); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { mixer.setBusVolume(0, 1.0F, 0.0F); }), HAYLEN_RESULT_STALE);
    EXPECT_EQ(resultOf([&] { static_cast<void>(mixer.findBus("missing")); }), HAYLEN_RESULT_NOT_FOUND);
}

TEST_F(MixerServiceTest, OpensTheFilesOfADecoderOfAPluginWhileItsOwnerLasts) {
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    decoders.add(beep.getClient(), owner);

    const auto file = std::make_shared<const std::vector<std::uint8_t>>(std::vector<std::uint8_t>{'B', 'E', 'E', 'P', 0, 0, 0, 0});
    const SoundStreamClient stream = decoders.open(io::LentPackageReader::lend(std::make_shared<io::MemoryReader>(file)));
    EXPECT_EQ(stream.getFormat().frames, kFrames);
    stream.release();

    lifetimes.end(owner);
    EXPECT_EQ(resultOf([&] { static_cast<void>(decoders.open(io::LentPackageReader::lend(std::make_shared<io::MemoryReader>(file)))); }), HAYLEN_RESULT_UNSUPPORTED);
}

TEST_F(MixerServiceTest, KeepsTheSpatializerAndTheZonesOfAPluginUntilTheirOwnerEnds) {
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    const MixerClient::Zone cave{.shape = MixerClient::ZoneShape::Sphere, .radius = 2.0F, .bus = mixer.findBus("sfx")};
    mixer.setSpatializer(left.getClient(), owner);
    const HaylenHandle zone = mixer.addZone(cave, owner);
    EXPECT_EQ(std::dynamic_pointer_cast<PanSpatializer>(getMixer().getSpatializer()), nullptr);
    EXPECT_TRUE(getMixer().getZone(zone));

    lifetimes.end(owner);
    EXPECT_NE(std::dynamic_pointer_cast<PanSpatializer>(getMixer().getSpatializer()), nullptr);
    EXPECT_FALSE(getMixer().getZone(zone));

    EXPECT_EQ(resultOf([&] { mixer.setSpatializer(left.getClient(), owner); }), HAYLEN_RESULT_STALE);
    EXPECT_NE(std::dynamic_pointer_cast<PanSpatializer>(getMixer().getSpatializer()), nullptr) << "A refused spatializer must place no voice.";
    EXPECT_EQ(resultOf([&] { mixer.addZone(cave, owner); }), HAYLEN_RESULT_STALE);
    EXPECT_FALSE(getMixer().getZone(zone + 1)) << "A refused zone must change no voice.";
}

// A live stream of the engine plays as it is, and a live stream of a plugin reaches its voice through the frames that the mixer moves for it in every frame.
TEST_F(MixerServiceTest, PlaysTheLiveStreamsOfTheEngineAndOfPlugins) {
    const MixerClient::PlayOptions options = MixerValues::makePlayOptions(mixer.findBus("sfx"));
    auto ring = std::make_shared<platform::AudioStream>(kRate, 1, platform::AudioStream::Format::Float32, kFrames);
    const std::vector<float> samples(kFrames, 0.25F);
    ASSERT_EQ(ring->push(std::span<const float>(samples)), kFrames);
    const HaylenHandle own = mixer.playStream(LiveStream::lend(ring), options);
    EXPECT_GT(hearPeak(1), 0.0F);
    mixer.stop(own, 0.0F);
    fixture.frames(5);
    EXPECT_EQ(hearPeak(1), 0.0F);

    const HaylenHandle foreign = mixer.playStream((new Tone())->getClient(), options);
    EXPECT_GT(hearPeak(3), 0.0F);
    EXPECT_TRUE(getMixer().isActive(foreign));
    mixer.stopAll(0.0F);
}

// A radio that starts its next tracks as one of them is read adds streams to the list that the mixer reads.
TEST_F(MixerServiceTest, ALiveStreamStartsOthersAsItIsRead) {
    const MixerClient::PlayOptions options = MixerValues::makePlayOptions(mixer.findBus("sfx"));
    std::vector<HaylenHandle> next;
    auto* const first = new Tone();
    // clang-format off
    first->reading = [&] {
        for (int index = 0; index < 16; ++index) {
            next.push_back(mixer.playStream((new Tone())->getClient(), options));
        }
    };
    // clang-format on
    const HaylenHandle voice = mixer.playStream(first->getClient(), options);
    EXPECT_GT(hearPeak(3), 0.0F);
    EXPECT_TRUE(getMixer().isActive(voice));
    ASSERT_EQ(next.size(), 16U);
    EXPECT_TRUE(getMixer().isActive(next.back()));
    mixer.stopAll(0.0F);
}

// A script hands the mixer of the contract the effects, the head and the music of the engine and reads them back through it, as a plugin that provides the mixer reads what the scripts give it.
TEST_F(MixerServiceTest, HandsBackTheEffectsOfTheEngineThatItKeeps) {
    const HaylenHandle bus = mixer.findBus("sfx");
    const auto gain = std::make_shared<Gain>(Gain::Settings{});
    EffectObject added(gain);
    mixer.addBusEffect(bus, added.take());
    const std::vector<std::shared_ptr<Effect>> listed = listBusEffects(bus);
    ASSERT_EQ(listed.size(), 1U);
    EXPECT_EQ(listed.front(), gain);

    const EffectObject removed(gain);
    mixer.removeBusEffect(bus, removed.getClient());
    EXPECT_TRUE(listBusEffects(bus).empty());

    // An effect that left the chain does nothing when it leaves again.
    EXPECT_EQ(resultOf([&] { mixer.removeBusEffect(bus, removed.getClient()); }), HAYLEN_RESULT_OK);
    EXPECT_EQ(resultOf([&] { static_cast<void>(listBusEffects(0)); }), HAYLEN_RESULT_STALE);
}

TEST_F(MixerServiceTest, LetsGoOfTheEffectsOfAVoiceThatDoesNotPlay) {
    const auto gain = std::make_shared<Gain>(Gain::Settings{});
    EffectObject given(gain);
    const std::array<HaylenObject, 1> effects{given.take().getObject()};
    EXPECT_EQ(resultOf([&] { static_cast<void>(mixer.play(sound.getClient(), {.bus = 0, .volume = 1.0F, .pitch = 1.0F, .effects = effects})); }), HAYLEN_RESULT_STALE);
    EXPECT_EQ(gain.use_count(), 1);
}

TEST_F(MixerServiceTest, HandsBackTheHeadTheSpeakersTheBusesAndTheMusic) {
    EXPECT_TRUE(mixer.getHrtfSet().empty());
    const HrtfSet head = HrtfSet::generate(kRate);
    mixer.setHrtfSet(head.getFile());
    EXPECT_TRUE(std::ranges::equal(mixer.getHrtfSet(), head.getFile()));
    mixer.setHrtfSet({});
    EXPECT_TRUE(mixer.getHrtfSet().empty());

    const std::uint32_t channels = mixer.getFormat().channels;
    EXPECT_EQ(mixer.getSpeaker(0), getMixer().getLayout().getSpeakers().front());
    EXPECT_EQ(resultOf([&] { static_cast<void>(mixer.getSpeaker(channels)); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(mixer.getBusName(mixer.findBus("music")), "music");
    EXPECT_EQ(resultOf([&] { static_cast<void>(mixer.getBusName(0)); }), HAYLEN_RESULT_STALE);

    EXPECT_EQ(resultOf([&] { mixer.getMusic().release(); }), HAYLEN_RESULT_NOT_FOUND);
    const HaylenHandle track = mixer.playMusic(sound.getClient(), MixerValues::makeMusicOptions(mixer.findBus("music")));
    const SoundClient music = mixer.getMusic();
    EXPECT_TRUE(SoundObject::find(music).isValid());
    music.release();
    EXPECT_EQ(mixer.getProcessMode(track), getMixer().getProcessMode(track));
    mixer.stopAll(0.0F);
}

} // namespace haylen::audio
