#pragma once

#include <cstdint>
#include <mutex>
#include <string_view>

#include "haylen/audio/MixClient.hpp"
#include "haylen/audio/OutputProvider.hpp"
#include "haylen/audio/PlaybackProvider.hpp"

namespace haylen::platform {

// The audio output of the test port, which hears nothing: the run loop of the port reads one period of the mix after each frame, as a platform that plays sound from its own loop does, and counts the frames it read. It plays at its own rate and with its own period, so the mixer converts the mix and reports the latency of this output.
class TestPortAudioOutput final : public audio::OutputProvider {
  public:
    static constexpr std::uint32_t kSampleRate = 44100;
    static constexpr std::uint32_t kChannels = 2;
    static constexpr std::uint32_t kPeriodFrames = 735;
    static constexpr std::uint32_t kPeriods = 3;

    [[nodiscard]] audio::PlaybackClient open(const audio::OutputClient::Request& request, audio::MixClient mix) override;
    [[nodiscard]] std::uint32_t getRouteChannels() noexcept override;
    [[nodiscard]] std::uint32_t getRouteChanges() noexcept override;

    // Reads one period of the mix of the playback that plays, on the frame thread.
    void play();

    [[nodiscard]] std::uint64_t getPlayedFrames() const noexcept {
        return playedFrames;
    }

  private:
    // The one playback of the output, which the mixer starts, stops and releases on the thread of its outputs while the run loop reads it on the frame thread.
    class TestPortPlayback final : public audio::PlaybackProvider {
      public:
        TestPortPlayback(TestPortAudioOutput& value, audio::MixClient source) noexcept : owner(value), mix(source) {}

        TestPortPlayback(const TestPortPlayback&) = delete;
        TestPortPlayback& operator=(const TestPortPlayback&) = delete;

        [[nodiscard]] audio::PlaybackClient::Format getFormat() noexcept override;
        void start() noexcept override;
        void stop() noexcept override;
        [[nodiscard]] bool isLocked() noexcept override;
        [[nodiscard]] std::string_view getFailure() noexcept override;
        void release() noexcept override;

        // Reads one period of the mix and returns the frames it read.
        [[nodiscard]] std::uint32_t render() noexcept;

      private:
        TestPortAudioOutput& owner;
        audio::MixClient mix;
    };

    // Held while the run loop reads a period, so a playback that stopped is read no more.
    std::mutex mutex;
    TestPortPlayback* playing = nullptr;
    std::uint64_t playedFrames = 0;
};

} // namespace haylen::platform
