#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/platform/AudioMixClient.hpp"
#include "haylen/platform/AudioOutputProvider.hpp"
#include "haylen/platform/AudioPlaybackProvider.hpp"

namespace haylen::platform {

// The audio output of the test port, which hears nothing: the run loop of the port reads one period of the mix after each frame, as a platform that plays sound from its own loop does, and counts the frames it read. It plays at its own rate and with its own period, so the mixer converts the mix and reports the latency of this output.
class TestPortAudioOutput final : public AudioOutputProvider {
  public:
    static constexpr std::uint32_t kSampleRate = 44100;
    static constexpr std::uint32_t kChannels = 2;
    static constexpr std::uint32_t kPeriodFrames = 735;
    static constexpr std::uint32_t kPeriods = 3;

    [[nodiscard]] AudioPlaybackClient open(const AudioOutputClient::Request& request, AudioMixClient mix) override;
    [[nodiscard]] std::uint32_t getRouteChannels() noexcept override;
    [[nodiscard]] std::uint32_t getRouteChanges() noexcept override;

    // Reads one period of the mix of the playback that plays, on the frame thread.
    void play();

    [[nodiscard]] std::uint64_t getPlayedFrames() const noexcept {
        return playedFrames;
    }

  private:
    // The one playback of the output, which the mixer starts and stops on the frame thread.
    class TestPortPlayback final : public AudioPlaybackProvider {
      public:
        TestPortPlayback(TestPortAudioOutput& value, AudioMixClient source) noexcept : owner(value), mix(source) {}

        TestPortPlayback(const TestPortPlayback&) = delete;
        TestPortPlayback& operator=(const TestPortPlayback&) = delete;

        [[nodiscard]] AudioPlaybackClient::Format getFormat() noexcept override;
        void start() noexcept override;
        void stop() noexcept override;
        [[nodiscard]] bool isLocked() noexcept override;
        [[nodiscard]] std::string_view getFailure() noexcept override;
        void release() noexcept override;

        // Reads one period of the mix and returns the frames it read.
        [[nodiscard]] std::uint32_t render() noexcept;

      private:
        TestPortAudioOutput& owner;
        AudioMixClient mix;
    };

    TestPortPlayback* playing = nullptr;
    std::uint64_t playedFrames = 0;
};

} // namespace haylen::platform
