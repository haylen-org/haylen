#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <span>
#include <thread>
#include <utility>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/audio/MixClient.hpp"
#include "haylen/audio/OutputProvider.hpp"
#include "haylen/audio/OutputSettings.hpp"
#include "haylen/audio/PlaybackProvider.hpp"
#include "haylen/audio/Tap.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/platform/Event.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::audio {

// Plays through an audio output that reads the mix only when the test asks it to, as if the time of the speakers were the time of the test, and that tells whether the mixer keeps it running.
class OutputRestTest : public MixerFixture {
  protected:
    static constexpr std::uint32_t kPeriod = 256;
    static constexpr float kFrameSeconds = 1.0F / 60.0F;

    class QuietOutput final : public OutputProvider {
      public:
        class QuietPlayback final : public PlaybackProvider {
          public:
            QuietPlayback(QuietOutput& value, const OutputClient::Request& request) noexcept : owner(value), format{.sampleRate = request.sampleRate, .channels = 2, .periodFrames = kPeriod, .periods = 2} {}

            QuietPlayback(const QuietPlayback&) = delete;
            QuietPlayback& operator=(const QuietPlayback&) = delete;

            [[nodiscard]] PlaybackClient::Format getFormat() noexcept override {
                return format;
            }

            void start() noexcept override {
                ++owner.starts;
                owner.running = true;
            }

            // As the contract of a playback asks, no period is being read once the stop returns.
            void stop() noexcept override {
                const std::scoped_lock lock(owner.reading);
                owner.running = false;
            }

            [[nodiscard]] bool isLocked() noexcept override {
                return owner.locked;
            }

            [[nodiscard]] bool canRest() noexcept override {
                return owner.rests;
            }

            void release() noexcept override {
                delete this;
            }

          private:
            QuietOutput& owner;
            PlaybackClient::Format format;
        };

        [[nodiscard]] PlaybackClient open(const OutputClient::Request& request, MixClient source) override {
            mix = source;
            auto* playback = new QuietPlayback(*this, request);
            return playback->getClient();
        }

        [[nodiscard]] std::uint32_t getRouteChannels() noexcept override {
            return 2;
        }

        [[nodiscard]] std::uint32_t getRouteChanges() noexcept override {
            return 0;
        }

        // Plays a period and returns its samples, or nothing once the playback stopped.
        [[nodiscard]] std::vector<float> play() {
            const std::scoped_lock lock(reading);
            if (!running) {
                return {};
            }

            const std::span<const std::byte> bytes = mix.render(kPeriod);
            const auto* const samples = reinterpret_cast<const float*>(bytes.data());
            return {samples, samples + bytes.size() / sizeof(float)};
        }

        MixClient mix;
        std::mutex reading;
        std::atomic<bool> running = false;
        std::atomic<bool> locked = false;
        std::atomic<bool> rests = true;
        std::atomic<int> starts = 0;
    };

    // The thread of the outputs starts and stops the playback, so the test waits for what it asked for.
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

    [[nodiscard]] std::unique_ptr<Mixer> openMixer(OutputSettings::Latency latency = OutputSettings::Latency::Balanced) {
        auto opened = std::make_unique<Mixer>(Mixer::Setup{.device = true, .sampleRate = kRate, .latency = latency, .output = output.getClient()}, jobs);
        // clang-format off
        EXPECT_TRUE(waitFor([&] {
            opened->update(0.0F);
            return !opened->isOutputOpening() && output.running;
        }));
        // clang-format on
        return opened;
    }

    // Lets the seconds pass for the frames and, while it runs, for the output.
    void pass(Mixer& target, float seconds) {
        double heard = 0.0;
        for (float elapsed = 0.0F; elapsed < seconds; elapsed += kFrameSeconds) {
            target.update(kFrameSeconds);
            for (heard += static_cast<double>(kFrameSeconds) * kRate; output.running && heard >= kPeriod; heard -= kPeriod) {
                static_cast<void>(output.play());
            }
        }
    }

    // An output that keeps running stops nothing, so the test ends the wait for a stop by closing the mixer, whose thread then did all that it was asked for.
    void expectAwake(std::unique_ptr<Mixer> target) {
        EXPECT_TRUE(output.running);
        EXPECT_EQ(target->getOutputState(), output.locked ? Mixer::OutputState::Locked : Mixer::OutputState::Running);
        target.reset();
        EXPECT_EQ(output.starts, 1);
        output.starts = 0;
    }

    QuietOutput output;
};

// The output stops once the app played nothing for ten seconds, a voice that waits paused included, while the app reads the same state and the time of the mix goes on, and the next voice plays from its first frame.
TEST_F(OutputRestTest, RestsWhileNothingPlaysAndPlaysTheNextSoundWhole) {
    const std::unique_ptr<Mixer> quiet = openMixer();
    const Mixer::VoiceId song = quiet->play(makeSine(440.0F), {.loop = true});
    pass(*quiet, 12.0F);
    EXPECT_TRUE(output.running);
    quiet->setPaused(song, true);
    pass(*quiet, 8.0F);
    EXPECT_TRUE(output.running);
    pass(*quiet, 4.0F);
    EXPECT_TRUE(waitFor([this] { return !output.running; }));
    EXPECT_EQ(quiet->getOutputState(), Mixer::OutputState::Running);
    EXPECT_TRUE(quiet->isOutputAvailable());
    EXPECT_TRUE(quiet->isPaused(song));

    static_cast<void>(quiet->play(decode(makePositions(kRate))));
    ASSERT_TRUE(waitFor([this] { return output.running.load(); }));
    EXPECT_EQ(output.starts, 2);
    quiet->update(kFrameSeconds);
    const std::vector<float> first = output.play();
    ASSERT_EQ(first.size(), std::size_t{kPeriod} * 2U);
    EXPECT_EQ(std::lround(first[0] * 32768.0F), 1);
    EXPECT_EQ(std::lround(first[2] * 32768.0F), 2);
}

// A tap that records the silence, an output that waits for the person, one whose platform never rests it and an app that asked for low latency keep the output running.
TEST_F(OutputRestTest, KeepsTheOutputWhereSomebodyNeedsIt) {
    std::unique_ptr<Mixer> recorded = openMixer();
    const std::shared_ptr<Tap> tap = recorded->openTap(64);
    pass(*recorded, 25.0F);
    expectAwake(std::move(recorded));

    output.locked = true;
    std::unique_ptr<Mixer> locked = openMixer();
    pass(*locked, 25.0F);
    expectAwake(std::move(locked));
    output.locked = false;

    output.rests = false;
    std::unique_ptr<Mixer> page = openMixer();
    pass(*page, 25.0F);
    expectAwake(std::move(page));
    output.rests = true;

    std::unique_ptr<Mixer> quick = openMixer(OutputSettings::Latency::Low);
    pass(*quick, 25.0F);
    expectAwake(std::move(quick));
}

// The first press of the person starts the output that rests, before the app plays the sound of the click, and a person who goes on pressing keeps it.
TEST_F(OutputRestTest, WakesWithThePressOfThePerson) {
    test::EngineFixture fixture({}, nullptr, {.audioOutput = output.getClient()});
    Mixer& quiet = fixture.engine().getService<Audio>().getMixer();
    ASSERT_TRUE(fixture.frameUntil([this] { return output.running.load(); }));
    // clang-format off
    const auto passFrames = [&](int seconds) {
        for (int frame = 0; frame < seconds * 60; ++frame) {
            fixture.frames(1);
            for (int period = 0; output.running && period < 4; ++period) {
                static_cast<void>(output.play());
            }
        }
    };
    // clang-format on
    passFrames(12);
    ASSERT_TRUE(waitFor([this] { return !output.running; }));

    fixture.handleEvent({.type = platform::Event::Type::KeyDown, .key = input::Key::A});
    fixture.frames(1);
    EXPECT_TRUE(waitFor([this] { return output.running.load(); }));
    EXPECT_EQ(quiet.getVoiceCount(), 0U);
    passFrames(12);
    EXPECT_TRUE(output.running);

    fixture.handleEvent({.type = platform::Event::Type::KeyUp, .key = input::Key::A});
    passFrames(12);
    EXPECT_TRUE(waitFor([this] { return !output.running; }));
}

} // namespace haylen::audio
