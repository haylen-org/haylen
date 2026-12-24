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
#include "haylen/audio/MixClient.hpp"
#include "haylen/audio/OutputProvider.hpp"
#include "haylen/audio/PlaybackProvider.hpp"
#include "support/AudioFiles.hpp"

namespace haylen::audio {

// Plays through an audio output whose playback reads the mix on a thread of its own, the way the audio thread of a platform does, so the tests see what the frame thread may touch while the output reads.
class PulledOutputTest : public MixerFixture {
  protected:
    class PulledPlayback final : public audio::PlaybackProvider {
      public:
        PulledPlayback(const audio::OutputClient::Request& request, audio::MixClient source, const std::atomic<bool>& lost) noexcept : format{.sampleRate = request.sampleRate, .channels = request.channels, .periodFrames = kPeriod, .periods = 2}, mix(source), unplugged(lost) {}

        PulledPlayback(const PulledPlayback&) = delete;
        PulledPlayback& operator=(const PulledPlayback&) = delete;

        [[nodiscard]] audio::PlaybackClient::Format getFormat() noexcept override {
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
            return unplugged ? "The speakers are unplugged." : std::string_view();
        }

        void release() noexcept override {
            stop();
            delete this;
        }

      private:
        void pull() {
            while (running) {
                static_cast<void>(mix.render(kPeriod));
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }

        audio::PlaybackClient::Format format;
        audio::MixClient mix;
        const std::atomic<bool>& unplugged;
        std::atomic<bool> running = false;
        std::thread reader;
    };

    class PulledOutput final : public audio::OutputProvider {
      public:
        [[nodiscard]] audio::PlaybackClient open(const audio::OutputClient::Request& request, audio::MixClient mix) override {
            auto* playback = new PulledPlayback(request, mix, unplugged);
            return playback->getClient();
        }

        // The output plays the channels that the stereo mix of the tests asks for, on two speakers.
        [[nodiscard]] std::uint32_t getRouteChannels() noexcept override {
            return 2;
        }

        [[nodiscard]] std::uint32_t getRouteChanges() noexcept override {
            return changes;
        }

        std::atomic<bool> unplugged = false;
        std::atomic<std::uint32_t> changes = 0;
    };

    // Waits until the output of the mixer opened or was refused.
    static void waitForOutput(Mixer& mixer) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (mixer.isOutputOpening() && std::chrono::steady_clock::now() < deadline) {
            mixer.update(0.0F);
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }

    static constexpr std::uint32_t kPeriod = 256;

    PulledOutput output;
};

TEST_F(PulledOutputTest, MovesTheCursorOfStreamedVoicesWhileTheDeviceReadsThem) {
    Mixer pulled({.device = true, .sampleRate = kRate, .output = output.getClient()}, jobs);
    waitForOutput(pulled);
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

// The app stays active while the person moves the plug, so only the route tells that there are speakers again.
TEST_F(PulledOutputTest, OpensAnOutputThatStoppedWorkingAgainOnceItsRouteMoves) {
    Mixer pulled({.device = true, .sampleRate = kRate, .output = output.getClient()}, jobs);
    waitForOutput(pulled);
    ASSERT_TRUE(pulled.isOutputAvailable());

    output.unplugged = true;
    pulled.update(0.0F);
    EXPECT_FALSE(pulled.isOutputAvailable());

    output.unplugged = false;
    ++output.changes;
    pulled.update(0.0F);
    waitForOutput(pulled);
    EXPECT_TRUE(pulled.isOutputAvailable());
}

} // namespace haylen::audio
