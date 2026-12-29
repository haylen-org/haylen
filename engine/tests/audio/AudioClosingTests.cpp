#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/audio/MixClient.hpp"
#include "haylen/audio/OutputProvider.hpp"
#include "haylen/audio/PlaybackProvider.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/platform/Event.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::audio {

// Plays through an output of the system that takes its time to stop, as one of Bluetooth headphones does, whose playback reads the mix on a thread of its own until it stopped.
class AudioClosingTest : public MixerFixture {
  protected:
    // What the output did in its order, and the gate that keeps every stop waiting while it is closed.
    class Record {
      public:
        void add(std::string line) {
            const std::scoped_lock lock(mutex);
            lines.push_back(std::move(line));
        }

        [[nodiscard]] std::vector<std::string> get() {
            const std::scoped_lock lock(mutex);
            return lines;
        }

        void setHolding(bool value) {
            {
                const std::scoped_lock lock(mutex);
                holding = value;
            }
            changed.notify_all();
        }

        void pass() {
            std::unique_lock lock(mutex);
            changed.wait_for(lock, std::chrono::seconds(30), [this] { return !holding; });
        }

      private:
        std::mutex mutex;
        std::condition_variable changed;
        std::vector<std::string> lines;
        bool holding = false;
    };

    class SlowPlayback final : public PlaybackProvider {
      public:
        SlowPlayback(std::string playbackName, Record& target, MixClient source) : name(std::move(playbackName)), record(target), mix(source) {}

        SlowPlayback(const SlowPlayback&) = delete;
        SlowPlayback& operator=(const SlowPlayback&) = delete;

        [[nodiscard]] PlaybackClient::Format getFormat() noexcept override {
            return {.sampleRate = kRate, .channels = 2, .periodFrames = kPeriod, .periods = 2};
        }

        void start() noexcept override {
            running = true;
            reader = std::thread([this] { read(); });
        }

        void stop() noexcept override {
            record.pass();
            running = false;
            if (reader.joinable()) {
                reader.join();
            }
        }

        void release() noexcept override {
            stop();
            record.add("close " + name);
            delete this;
        }

      private:
        static constexpr std::uint32_t kPeriod = 256;

        void read() {
            while (running) {
                static_cast<void>(mix.render(kPeriod));
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }

        std::string name;
        Record& record;
        MixClient mix;
        std::atomic<bool> running = false;
        std::thread reader;
    };

    class SlowOutput final : public OutputProvider {
      public:
        explicit SlowOutput(Record& target) noexcept : record(target) {}

        [[nodiscard]] PlaybackClient open(const OutputClient::Request&, MixClient mix) override {
            const std::string name = std::to_string(++opened);
            record.add("open " + name);
            auto* playback = new SlowPlayback(name, record, mix);
            return playback->getClient();
        }

        [[nodiscard]] std::uint32_t getRouteChannels() noexcept override {
            return 2;
        }

        [[nodiscard]] std::uint32_t getRouteChanges() noexcept override {
            return 0;
        }

      private:
        Record& record;
        std::atomic<int> opened = 0;
    };

    // Updates the mixer until it plays through the output, or gives up after a while.
    static bool waitForOutput(Mixer& target) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (target.isOutputOpening() || !target.isOutputAvailable()) {
            if (std::chrono::steady_clock::now() > deadline) {
                return false;
            }

            target.update(0.0F);
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        return true;
    }

    Record record;
    SlowOutput output{record};
};

// The frames go on while the system still stops the output, and the output that opens in its place waits until it closed.
TEST_F(AudioClosingTest, NoFrameWaitsForAnOutputThatCloses) {
    Mixer played({.device = true, .sampleRate = kRate, .output = output.getClient()}, jobs);
    ASSERT_TRUE(waitForOutput(played));
    const Mixer::VoiceId voice = played.play(makeTone(toFrames(1.0F)), {.loop = true});

    // Nothing but this test opens the gate, so each call returns only because it does not wait for the system.
    record.setHolding(true);
    played.beginInterruption();
    played.endInterruption();
    EXPECT_TRUE(played.isOutputOpening());
    const double held = played.getTime(voice);
    for (int frame = 0; frame < 30; ++frame) {
        played.update(1.0F / 60.0F);
    }

    EXPECT_NEAR(played.getTime(voice), held + 0.5, 0.05) << "The voices go on without sound until the next output opens.";
    EXPECT_EQ(record.get(), (std::vector<std::string>{"open 1"}));

    record.setHolding(false);
    ASSERT_TRUE(waitForOutput(played));
    EXPECT_EQ(record.get(), (std::vector<std::string>{"open 1", "close 1", "open 2"}));
}

// The output reads nothing of a mixer that goes away, which waits for it, so nobody meets it half closed.
TEST_F(AudioClosingTest, AMixerThatEndsWaitsForItsOutput) {
    std::thread system;
    {
        Mixer played({.device = true, .sampleRate = kRate, .output = output.getClient()}, jobs);
        ASSERT_TRUE(waitForOutput(played));
        played.play(makeTone(toFrames(1.0F)), {.loop = true});
        record.setHolding(true);
        // clang-format off
        system = std::thread([this] {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            record.setHolding(false);
        });
        // clang-format on
    }

    EXPECT_EQ(record.get(), (std::vector<std::string>{"open 1", "close 1"}));
    system.join();
}

// An app that restarts, or that another one launches, opens its output once the one of the app before it closed.
TEST_F(AudioClosingTest, AnAppThatStartsNeverMeetsTheOutputOfTheOneBefore) {
    test::EngineFixture fixture({}, nullptr, {.audioOutput = output.getClient()});
    const auto plays = [&fixture] { return fixture.engine().getService<Audio>().getMixer().getOutputState() == Mixer::OutputState::Running; };
    ASSERT_TRUE(fixture.frameUntil(plays));
    fixture.engine().getService<Audio>().getMixer().play(makeTone(toFrames(1.0F)), {.loop = true});
    fixture.frames(2);

    fixture.restart();
    ASSERT_TRUE(fixture.frameUntil(plays));
    fixture.launch({{"haylen.json", R"({"name": "Guest", "identifier": "com.haylen.app.guest"})"}});
    ASSERT_TRUE(fixture.frameUntil(plays));
    EXPECT_EQ(record.get(), (std::vector<std::string>{"open 1", "close 1", "open 2", "close 2", "open 3"}));
}

} // namespace haylen::audio
