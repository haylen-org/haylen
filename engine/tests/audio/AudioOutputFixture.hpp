#pragma once

#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "haylen/audio/MixClient.hpp"
#include "haylen/audio/OutputProvider.hpp"
#include "haylen/audio/PlaybackProvider.hpp"
#include "haylen/core/Log.hpp"

namespace haylen::audio {

// Plays through an audio output that refuses the audio until a test lets it through, the way a browser without `AudioWorklet` or an iOS audio session that another app holds refuses it, and that a test can keep waiting the way an audio service that hangs does. Its playback never reads the mix, waits for the person while the test locks it and stops working when the test fails it.
class AudioOutputFixture : public MixerFixture {
  protected:
    static constexpr float kFrameSeconds = 1.0F / 60.0F;
    static constexpr std::chrono::seconds kAnswerTimeout{30};

    class TestPlayback final : public PlaybackProvider {
      public:
        // A request without channels leaves them to the output, which plays two.
        explicit TestPlayback(const OutputClient::Request& request) noexcept : format{.sampleRate = request.sampleRate, .channels = request.channels == 0 ? 2U : request.channels, .periodFrames = 256, .periods = 2} {}

        TestPlayback(const TestPlayback&) = delete;
        TestPlayback& operator=(const TestPlayback&) = delete;

        [[nodiscard]] PlaybackClient::Format getFormat() noexcept override {
            return format;
        }

        void start() noexcept override {}
        void stop() noexcept override {}

        [[nodiscard]] bool isLocked() noexcept override {
            return locked;
        }

        [[nodiscard]] std::string_view getFailure() noexcept override {
            return failing ? "The test refused the context after the output opened." : std::string_view();
        }

        void release() noexcept override {
            ++closedDevices;
            delete this;
        }

      private:
        PlaybackClient::Format format;
    };

    class TestOutput final : public OutputProvider {
      public:
        [[nodiscard]] PlaybackClient open(const OutputClient::Request& request, MixClient) override {
            std::unique_lock lock(gateMutex);
            if (!gate.wait_for(lock, kAnswerTimeout, [] { return answering; })) {
                ADD_FAILURE() << "The test kept the opening of the output waiting longer than it allows.";
                throw std::runtime_error("The test never answered the opening of the output.");
            }

            lock.unlock();
            if (!accepting) {
                throw std::runtime_error("The test refuses the audio.");
            }

            auto* playback = new TestPlayback(request);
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

    // The output outlives every test, since an opening that a hang abandons ends on a worker of the job system after its mixer.
    [[nodiscard]] static OutputClient getTestOutput() {
        static auto* const output = new TestOutput();
        return output->getClient();
    }

    void SetUp() override {
        accepting = false;
        locked = false;
        failing = false;
        answering = true;
        closedDevices = 0;
        // clang-format off
        listener = core::Log::addListener([this](core::Log::Level level, std::string_view line) {
            const std::scoped_lock lock(linesMutex);
            lines.emplace_back(level, std::string(line));
        });
        // clang-format on
    }

    void TearDown() override {
        answer();
        core::Log::removeListener(listener);
    }

    // Keeps every opening waiting until `answer`, the way an audio service that hangs keeps the system from answering.
    static void hang() {
        const std::scoped_lock lock(gateMutex);
        answering = false;
    }

    static void answer() {
        {
            const std::scoped_lock lock(gateMutex);
            answering = true;
        }
        gate.notify_all();
    }

    // Updates the mixer frame by frame over the seconds, as the engine does.
    static void play(Mixer& target, float seconds) {
        for (float elapsed = 0.0F; elapsed + kFrameSeconds / 2.0F < seconds; elapsed += kFrameSeconds) {
            target.update(kFrameSeconds);
        }
    }

    // Waits for the thread that opens the device, updating the mixer without letting time pass, as the frames of an app that the system keeps waiting do.
    static bool settle(Mixer& target) {
        // clang-format off
        return waitFor([&target] {
            target.update(0.0F);
            return !target.isOutputOpening();
        });
        // clang-format on
    }

    static bool waitFor(const std::function<bool()>& condition) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (!condition()) {
            if (std::chrono::steady_clock::now() > deadline) {
                return false;
            }

            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        return true;
    }

    [[nodiscard]] std::vector<std::string> getLines(core::Log::Level level) {
        const std::scoped_lock lock(linesMutex);
        std::vector<std::string> found;
        for (const auto& [lineLevel, line] : lines) {
            if (lineLevel == level) {
                found.push_back(line);
            }
        }

        return found;
    }

    [[nodiscard]] std::vector<std::string> getWarnings() {
        return getLines(core::Log::Level::Warning);
    }

    static inline std::atomic<bool> accepting = false;
    static inline std::atomic<bool> locked = false;
    static inline std::atomic<bool> failing = false;
    static inline bool answering = true;
    static inline std::mutex gateMutex;
    static inline std::condition_variable gate;
    static inline std::atomic<int> closedDevices = 0;

    OutputClient testOutput = getTestOutput();

    std::mutex linesMutex;
    std::vector<std::pair<core::Log::Level, std::string>> lines;
    std::uint64_t listener = 0;
};

} // namespace haylen::audio
