#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "audio/SoundData.hpp"
#include "haylen/assets/LoadError.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/audio/Decoder.hpp"
#include "haylen/audio/Decoders.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/io/PackageReader.hpp"
#include "support/AudioFiles.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::audio {

// Reads sounds through the decoders of the engine and through a decoder that a plugin adds.
class DecodersTest : public MixerFixture {
  protected:
    // Decodes the files of a format of the test, the bytes "BEEP" and a frame count, into that many mono frames of one value at 48000 hertz.
    class BeepDecoder final : public Decoder {
      public:
        class Beep final : public Decoder::Stream {
          public:
            explicit Beep(std::uint64_t count) : frames(count) {}

            [[nodiscard]] std::uint32_t getChannels() const noexcept override {
                return 1;
            }
            [[nodiscard]] std::uint32_t getSampleRate() const noexcept override {
                return kRate;
            }
            [[nodiscard]] std::uint64_t getLength() override {
                return frames;
            }
            [[nodiscard]] std::uint64_t read(std::span<float> target) override {
                const std::uint64_t count = std::min<std::uint64_t>(target.size(), frames - cursor);
                std::fill_n(target.begin(), count, kValue);
                cursor += count;
                return count;
            }
            bool seek(std::uint64_t frame) override {
                if (frame > frames) {
                    return false;
                }

                cursor = frame;
                return true;
            }

          private:
            std::uint64_t frames;
            std::uint64_t cursor = 0;
        };

        static constexpr float kValue = 0.25F;

        [[nodiscard]] std::span<const std::string_view> getExtensions() const noexcept override {
            return kExtensions;
        }
        [[nodiscard]] bool recognizes(io::PackageReader& reader) const override {
            std::array<std::uint8_t, 4> magic{};
            return reader.read(0, magic) == magic.size() && std::ranges::equal(magic, std::string_view("BEEP"));
        }
        [[nodiscard]] std::unique_ptr<Stream> open(std::shared_ptr<io::PackageReader> reader) const override {
            std::array<std::uint8_t, 1> count{};
            if (reader->read(4, count) != count.size()) {
                throw std::runtime_error("The beep file has no frame count.");
            }

            return std::make_unique<Beep>(std::uint64_t{count[0]} * 100);
        }

      private:
        static constexpr std::array<std::string_view, 1> kExtensions{".beep"};
    };

    // Names its extension without the dot.
    class DotlessDecoder final : public Decoder {
      public:
        [[nodiscard]] std::span<const std::string_view> getExtensions() const noexcept override {
            return kExtensions;
        }
        [[nodiscard]] bool recognizes(io::PackageReader&) const override {
            return false;
        }
        [[nodiscard]] std::unique_ptr<Stream> open(std::shared_ptr<io::PackageReader>) const override {
            return nullptr;
        }

      private:
        static constexpr std::array<std::string_view, 1> kExtensions{"opus"};
    };

    // A beep file of the count of hundreds of frames.
    [[nodiscard]] static std::vector<std::uint8_t> makeBeep(std::uint8_t hundreds) {
        return {'B', 'E', 'E', 'P', hundreds};
    }
};

TEST_F(DecodersTest, FindsTheDecoderOfEveryFormatOfTheEngineByItsFirstBytes) {
    const Decoders& decoders = getDecoders();
    EXPECT_EQ(decoders.getExtensions(), (std::vector<std::string>{".ogg", ".wav", ".flac", ".mp3"}));

    for (const std::string name : {"tone.ogg", "notes.ogg", "tone.mp3", "tone-without-header.mp3", "tone.flac"}) {
        SCOPED_TRACE(name);
        const std::shared_ptr<io::PackageReader> reader = makeReader(test::AudioFiles::read(name));
        const std::shared_ptr<const Decoder> decoder = decoders.find(*reader);
        const std::string extension = name.substr(name.rfind('.'));
        EXPECT_TRUE(std::ranges::find(decoder->getExtensions(), extension) != decoder->getExtensions().end());
        EXPECT_GT(decoder->open(reader)->getSampleRate(), 0U);
    }

    const std::shared_ptr<io::PackageReader> wav = makeReader(test::TestFiles::wav(kRate, 1, makeSignal(16, 1, 0.5F)));
    const std::shared_ptr<const Decoder> wavDecoder = decoders.find(*wav);
    EXPECT_TRUE(std::ranges::find(wavDecoder->getExtensions(), ".wav") != wavDecoder->getExtensions().end());

    try {
        static_cast<void>(decoders.find(*makeReader(makeBeep(1))));
        FAIL() << "A file of no format of the engine found a decoder.";
    } catch (const std::runtime_error& error) {
        EXPECT_STREQ(error.what(), "Audio data is not a file of a sound format that the engine or a plugin decodes, which are .ogg, .wav, .flac, .mp3.");
    }
}

TEST_F(DecodersTest, ReadsTheFilesOfADecoderOfAPluginWhileItsOwnerLives) {
    Decoders decoders;
    core::LifetimeSource engine;
    core::LifetimeSource plugin;
    static_cast<void>(addEngineDecoders(decoders, engine.getLifetime()));
    core::Connection connection = decoders.add(std::make_shared<BeepDecoder>(), plugin.getLifetime());
    EXPECT_EQ(decoders.getExtensions().front(), ".beep");

    const Sound decoded = Sound::decode(decoders, makeReader(makeBeep(3)));
    EXPECT_EQ(decoded.getFrameCount(), 300U);
    EXPECT_EQ(decoded.getData()->getContent()->samples.front(), BeepDecoder::kValue);
    const Sound streamed = Sound::stream(decoders, makeReader(makeBeep(2)));
    EXPECT_TRUE(streamed.isStreamed());
    EXPECT_EQ(streamed.getFrameCount(), 200U);

    // A decoded sound keeps its frames, and a sound of the format no longer reads once the owner ended.
    plugin.end();
    EXPECT_FALSE(connection.isConnected());
    EXPECT_EQ(decoded.getFrameCount(), 300U);
    EXPECT_THROW(static_cast<void>(Sound::decode(decoders, makeReader(makeBeep(3)))), std::runtime_error);
    EXPECT_EQ(decoders.getExtensions(), (std::vector<std::string>{".ogg", ".wav", ".flac", ".mp3"}));
}

TEST_F(DecodersTest, RefusesADecoderWhoseExtensionsHaveNoDot) {
    Decoders decoders;
    try {
        static_cast<void>(decoders.add(std::make_shared<DotlessDecoder>(), {}));
        FAIL() << "A decoder of an extension without its dot was added.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The sound decoder names the extension \"opus\". Name each extension with its dot, such as \".opus\".");
    }
}

TEST_F(DecodersTest, LoadsTheExtensionsThatAPluginAddsAsSounds) {
    const std::vector<std::uint8_t> beep = makeBeep(4);
    test::EngineFixture fixture({{"content/sfx/alarm.beep", std::string(beep.begin(), beep.end())}});
    assets::Manager& assets = fixture.engine().getAssets();
    core::LifetimeSource plugin;
    static_cast<void>(fixture.engine().getService<Decoders>().add(std::make_shared<BeepDecoder>(), plugin.getLifetime()));
    EXPECT_THROW(static_cast<void>(assets.getTypeForPath("sfx/alarm.beep")), assets::LoadError);

    static_cast<void>(assets.addExtensions("sound", {".BEEP"}, plugin.getLifetime()));
    EXPECT_EQ(assets.getTypeForPath("sfx/alarm.beep"), "sound");
    const auto sound = assets.load<std::shared_ptr<SoundData>>("sound", "sfx/alarm.beep");
    ASSERT_NE(sound, nullptr);
    EXPECT_EQ(Sound(sound).getFrameCount(), 400U);

    plugin.end();
    EXPECT_THROW(static_cast<void>(assets.getTypeForPath("sfx/alarm.beep")), assets::LoadError);
    EXPECT_THROW(static_cast<void>(assets.addExtensions("melody", {".beep"}, {})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(assets.addExtensions("sound", {"beep"}, {})), std::invalid_argument);
}

} // namespace haylen::audio
