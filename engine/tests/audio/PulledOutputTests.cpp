#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "haylen/platform/AudioMixClient.hpp"
#include "haylen/platform/AudioOutputProvider.hpp"
#include "haylen/platform/AudioPlaybackProvider.hpp"
#include "support/AudioFiles.hpp"

namespace haylen::audio {

// Plays through an audio output whose playback reads the mix on a thread of its own, the way the audio thread of a platform does, so the tests see what the frame thread may touch while the output reads.
class PulledOutputTest : public MixerFixture {
  protected:
    class PulledPlayback final : public platform::AudioPlaybackProvider {
      public:
        PulledPlayback(const platform::AudioOutputClient::Request& request, platform::AudioMixClient source) noexcept : format{.sampleRate = request.sampleRate, .channels = request.channels, .periodFrames = kPeriod, .periods = 2}, mix(source) {}

        PulledPlayback(const PulledPlayback&) = delete;
        PulledPlayback& operator=(const PulledPlayback&) = delete;

        [[nodiscard]] platform::AudioPlaybackClient::Format getFormat() noexcept override {
            return format;
        }

        void start() noexcept override {
            running = true;
            reader = std::thread([this] { pull(); });
        }

        void stop() noexcept override {
            running = false;
            if (reader.joinable()) {
                reader.join();
            }
        }

        [[nodiscard]] bool isLocked() noexcept override {
            return false;
        }

        [[nodiscard]] std::string_view getFailure() noexcept override {
            return {};
        }

        void release() noexcept override {
            stop();
            delete this;
        }

      private:
        void pull() {
            while (running) {
                (void)mix.render(kPeriod);
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }

        platform::AudioPlaybackClient::Format format;
        platform::AudioMixClient mix;
        std::atomic<bool> running = false;
        std::thread reader;
    };

    class PulledOutput final : public platform::AudioOutputProvider {
      public:
        [[nodiscard]] platform::AudioPlaybackClient open(const platform::AudioOutputClient::Request& request, platform::AudioMixClient mix) override {
            auto* playback = new PulledPlayback(request, mix);
            return playback->getClient();
        }

        // The output plays the channels that the stereo mix of the tests asks for, on two speakers.
        [[nodiscard]] std::uint32_t getRouteChannels() noexcept override {
            return 2;
        }

        [[nodiscard]] std::uint32_t getRouteChanges() noexcept override {
            return 0;
        }
    };

    static constexpr std::uint32_t kPeriod = 256;

    PulledOutput output;
};

TEST_F(PulledOutputTest, MovesTheCursorOfStreamedVoicesWhileTheDeviceReadsThem) {
    Mixer pulled({.device = true, .sampleRate = kRate, .output = output.getClient()}, jobs);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (pulled.isOutputOpening() && std::chrono::steady_clock::now() < deadline) {
        pulled.update(0.0F);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    ASSERT_TRUE(pulled.isOutputAvailable());

    for (const std::string name : {"tone.ogg", "tone.mp3"}) {
        const Sound sound = stream(makeReader(test::AudioFiles::read(name)));
        EXPECT_NEAR(sound.getDuration(), 2.0F, 0.1F) << name;
        const Mixer::VoiceId voice = pulled.play(sound, {.loop = true});
        for (int step = 0; step < 40; ++step) {
            pulled.setCursor(voice, static_cast<float>(step % 4) * 0.5F);
            pulled.update(1.0F / 60.0F);
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }

        pulled.setCursor(voice, 1000.0F);
        EXPECT_LE(pulled.getCursor(voice), sound.getDuration() + 0.01F) << name;
        pulled.stop(voice);
    }
}

} // namespace haylen::audio
