#include <gtest/gtest.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <mutex>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "haylen/audio/Gain.hpp"
#include "haylen/audio/MixClient.hpp"
#include "haylen/audio/OutputProvider.hpp"
#include "haylen/audio/PlaybackProvider.hpp"
#include "haylen/audio/Tap.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::audio {

// Opens taps on the master bus of a mixer that renders on demand, and of mixers whose output plays on its own, and compares what the taps hear with what the output plays.
class AudioTapTest : public MixerFixture {
  protected:
    // A playback that reads the mix on a thread of its own, the way the audio thread of a platform does, and keeps everything it played.
    class RecordingPlayback final : public audio::PlaybackProvider {
      public:
        RecordingPlayback(const audio::OutputClient::Request& request, audio::MixClient source, std::vector<float>& record, std::mutex& lock, std::atomic<int>& allowed) noexcept : format{.sampleRate = request.sampleRate, .channels = request.channels, .periodFrames = kPeriod, .periods = 2}, mix(source), played(record), mutex(lock), allowance(allowed) {}

        RecordingPlayback(const RecordingPlayback&) = delete;
        RecordingPlayback& operator=(const RecordingPlayback&) = delete;

        [[nodiscard]] audio::PlaybackClient::Format getFormat() noexcept override {
            return format;
        }

        void start() noexcept override {
            stopping = false;
            reader = std::thread([this] { pull(); });
        }

        void stop() noexcept override {
            stopping = true;
            if (reader.joinable()) {
                reader.join();
            }
        }

        void release() noexcept override {
            stop();
            delete this;
        }

      private:
        // Each period starts as a value that no mix makes, so a period that the mix leaves unfilled shows in the record. The audio thread of a platform can ask for a period while the engine stops the output, so the reader plays one more period once the stop began.
        void pull() {
            std::vector<float> samples(static_cast<std::size_t>(kPeriod) * format.channels);
            bool last = false;
            while (!last) {
                last = stopping;
                if (!last && !takePeriod()) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(1));
                    continue;
                }

                std::ranges::fill(samples, kUnfilled);
                const std::span<const std::byte> mixed = mix.render(kPeriod);
                std::memcpy(samples.data(), mixed.data(), mixed.size());
                {
                    const std::scoped_lock hold(mutex);
                    played.insert(played.end(), samples.begin(), samples.end());
                }

                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }

        // Takes one period of the allowance, which changes only when one is left, so a value that the test sets at the same moment stays exact.
        [[nodiscard]] bool takePeriod() noexcept {
            int left = allowance;
            return left > 0 && allowance.compare_exchange_strong(left, left - 1);
        }

        audio::PlaybackClient::Format format;
        audio::MixClient mix;
        std::vector<float>& played;
        std::mutex& mutex;
        std::atomic<int>& allowance;
        std::atomic<bool> stopping = false;
        std::thread reader;
    };

    class RecordingOutput final : public audio::OutputProvider {
      public:
        RecordingOutput(std::vector<float>& record, std::mutex& lock) noexcept : played(record), mutex(lock) {}

        [[nodiscard]] audio::PlaybackClient open(const audio::OutputClient::Request& request, audio::MixClient mix) override {
            auto* playback = new RecordingPlayback(request, mix, played, mutex, allowance);
            return playback->getClient();
        }

        // The output plays the channels that the stereo mix of the tests asks for, on two speakers.
        [[nodiscard]] std::uint32_t getRouteChannels() noexcept override {
            return 2;
        }

        [[nodiscard]] std::uint32_t getRouteChanges() noexcept override {
            return 0;
        }

        // The output plays this many more periods before it stops, and as many as it likes until this says otherwise.
        void allow(int periods) noexcept {
            allowance = periods;
        }

      private:
        std::vector<float>& played;
        std::mutex& mutex;
        std::atomic<int> allowance = std::numeric_limits<int>::max();
    };

    static constexpr std::uint32_t kPeriod = 256;
    static constexpr float kUnfilled = std::numeric_limits<float>::quiet_NaN();

    // Reads every frame that waits in the tap.
    [[nodiscard]] static std::vector<float> drain(Tap& tap) {
        std::vector<float> samples(tap.getAvailableFrames() * tap.getChannels());
        const std::size_t frames = tap.read(samples);
        samples.resize(frames * tap.getChannels());
        return samples;
    }

    // Returns where the stretch that a tap heard starts in what the output played, placed by the first frame of the voice, which no other frame of the record holds, or the end of the record when the stretch is not there whole.
    [[nodiscard]] std::vector<float>::const_iterator findHeard(const std::vector<float>& heard) const {
        const auto sound = std::ranges::find_if(heard, [](float sample) { return sample != 0.0F; });
        const std::ptrdiff_t before = (sound - heard.begin()) / 2 * 2;
        if (sound == heard.end() || std::ssize(heard) - before < 2) {
            return played.end();
        }

        const auto anchor = heard.begin() + before;
        const auto found = std::search(played.begin(), played.end(), anchor, anchor + 2);
        if (found == played.end() || found - played.begin() < before || played.end() - (found - before) < std::ssize(heard)) {
            return played.end();
        }

        return found - before;
    }

    std::mutex playedMutex;
    std::vector<float> played;
    RecordingOutput recording{played, playedMutex};
};

TEST_F(AudioTapTest, HearsExactlyWhatTheMixRendersOnEveryTap) {
    const std::shared_ptr<Tap> first = mixer.openTap(4096);
    const std::shared_ptr<Tap> second = mixer.openTap(4096);
    EXPECT_EQ(first->getSampleRate(), kRate);
    EXPECT_EQ(first->getChannels(), 2U);
    EXPECT_EQ(first->getCapacity(), 4096U);

    mixer.play(makeSine(440.0F));
    std::vector<float> rendered(1024 * 2);
    mixer.render(rendered);

    EXPECT_EQ(first->getAvailableFrames(), 1024U);
    EXPECT_EQ(drain(*first), rendered);
    EXPECT_EQ(drain(*second), rendered);
    EXPECT_EQ(first->getAvailableFrames(), 0U);
    EXPECT_EQ(first->getDroppedFrames(), 0U);

    // A read into fewer samples than wait moves whole frames, the oldest first.
    mixer.render(rendered);
    std::vector<float> part(301);
    EXPECT_EQ(first->read(part), 150U);
    EXPECT_TRUE(std::equal(part.begin(), part.begin() + 300, rendered.begin()));
    EXPECT_EQ(first->getAvailableFrames(), 1024U - 150U);
}

// A tap of a bus hears the voices of that bus and of the buses under it alone, at the volume of the bus and through its effects, while the mix stays as it is without the tap.
TEST_F(AudioTapTest, HearsOneBusAlone) {
    const Mixer::BusId drums = mixer.addBus("drums", {.parent = Mixer::kMusic});
    mixer.play(makeTone(toFrames(1.0F), 0.4F), {.bus = drums});
    mixer.play(makeTone(toFrames(1.0F), 0.2F), {.bus = Mixer::kSfx});
    mixer.setBusVolume(Mixer::kMusic, 0.5F);
    mixer.addBusEffect(Mixer::kMusic, std::make_shared<Gain>(Gain::Settings{.volume = 0.5F}));
    mixer.setBusVolume(Mixer::kMaster, 0.5F);
    const float before = settledPeak(256);

    const std::shared_ptr<Tap> drum = mixer.openTap(4096, drums);
    const std::shared_ptr<Tap> music = mixer.openTap(4096, Mixer::kMusic);
    const std::shared_ptr<Tap> voices = mixer.openTap(4096, Mixer::kUi);
    const std::shared_ptr<Tap> output = mixer.openTap(4096, Mixer::kMaster);
    std::vector<float> rendered(1024 * 2);
    mixer.render(rendered);
    EXPECT_FLOAT_EQ(*std::ranges::max_element(rendered), before);
    EXPECT_EQ(drain(*output), rendered);
    // clang-format off
    const auto expectLevel = [](Tap& tap, float level) {
        const std::vector<float> heard = drain(tap);
        ASSERT_EQ(heard.size(), 1024U * 2U);
        EXPECT_TRUE(std::ranges::all_of(heard, [level](float sample) { return std::abs(sample - level) < 1e-4F; })) << "The tap heard " << heard.front() << " in place of " << level << ".";
    };
    // clang-format on
    expectLevel(*drum, 0.4F);
    expectLevel(*music, 0.1F);
    expectLevel(*voices, 0.0F);

    // A bus that goes closes its tap and leaves its voices to the bus above it, and the end of a tap leaves the mix alone.
    mixer.removeBus(drums);
    EXPECT_FALSE(drum->isOpen());
    EXPECT_TRUE(music->isOpen());
    music->close();
    mixer.update(0.0F);
    mixer.render(rendered);
    EXPECT_EQ(drain(*output), rendered);
    EXPECT_FLOAT_EQ(*std::ranges::max_element(rendered), before);
    EXPECT_THROW(static_cast<void>(mixer.openTap(64, drums)), std::invalid_argument);
}

// The output mute silences the tap too, since the tap hears what the output plays.
TEST_F(AudioTapTest, HearsTheMuteOfTheOutput) {
    mixer.play(makeTone(toFrames(1.0F)));
    mixer.setOutputMuted(true);
    peak(2048);
    const std::shared_ptr<Tap> tap = mixer.openTap(8192);
    EXPECT_EQ(peak(512), 0.0F);
    const std::vector<float> muted = drain(*tap);
    ASSERT_EQ(muted.size(), 512U * 2U);
    EXPECT_TRUE(std::ranges::all_of(muted, [](float sample) { return sample == 0.0F; }));
}

TEST_F(AudioTapTest, DropsAndCountsTheFramesThatDoNotFit) {
    const std::shared_ptr<Tap> tap = mixer.openTap(256);
    mixer.play(makeTone(toFrames(1.0F)));
    std::vector<float> rendered(1000 * 2);
    mixer.render(rendered);

    EXPECT_EQ(tap->getAvailableFrames(), 256U);
    EXPECT_EQ(tap->getDroppedFrames(), 1000U - 256U);
    const std::vector<float> kept = drain(*tap);
    EXPECT_TRUE(std::equal(kept.begin(), kept.end(), rendered.begin()));

    mixer.render(std::span<float>(rendered.data(), 100 * 2));
    EXPECT_EQ(tap->getAvailableFrames(), 100U);
    EXPECT_EQ(tap->getDroppedFrames(), 1000U - 256U);
}

// A closed tap keeps the frames that wait in it and hears nothing more, and a tap that nothing but the mixer holds closes at the next update, which frees its place.
TEST_F(AudioTapTest, ClosesOnRequestAndOnceNothingHoldsIt) {
    const std::shared_ptr<Tap> tap = mixer.openTap(1024);
    std::vector<float> rendered(64 * 2);
    mixer.render(rendered);
    tap->close();
    EXPECT_FALSE(tap->isOpen());
    tap->close();
    mixer.render(rendered);
    EXPECT_EQ(tap->getAvailableFrames(), 64U);

    std::vector<std::shared_ptr<Tap>> taps;
    for (std::size_t index = 0; index < Mixer::kMaxTaps; ++index) {
        taps.push_back(mixer.openTap(16));
    }

    EXPECT_THROW(static_cast<void>(mixer.openTap(16)), std::length_error);
    EXPECT_THROW(static_cast<void>(mixer.openTap(0)), std::invalid_argument);

    const std::weak_ptr<Tap> released = taps.back();
    taps.pop_back();
    EXPECT_FALSE(released.expired());
    mixer.update(0.0F);
    EXPECT_TRUE(released.expired());
    EXPECT_NE(mixer.openTap(16), nullptr);
}

TEST_F(AudioTapTest, ClosesWhenTheMixerGoes) {
    std::shared_ptr<Tap> tap;
    {
        Mixer local({.device = false, .sampleRate = kRate, .maxVoices = 4}, jobs);
        tap = local.openTap(64);
        std::vector<float> rendered(32 * 2);
        local.render(rendered);
    }

    EXPECT_FALSE(tap->isOpen());
    EXPECT_EQ(tap->getAvailableFrames(), 32U);
    tap->close();
}

// Rendering into the taps and reading them allocates nothing once the mixer mixed its first blocks.
TEST_F(AudioTapTest, MixesIntoTapsAndReadsThemWithoutAllocating) {
    const std::shared_ptr<Tap> tap = mixer.openTap(4096);
    mixer.play(makeSine(220.0F), {.loop = true});
    std::vector<float> rendered(512 * 2);
    std::vector<float> read(512 * 2);
    for (int block = 0; block < 4; ++block) {
        mixer.render(rendered);
        tap->read(read);
    }

    std::size_t frames = 0;
    std::size_t allocated = 0;
    {
        const test::AllocationTracker tracker;
        for (int block = 0; block < 64; ++block) {
            mixer.render(rendered);
            frames += tap->read(read);
        }

        allocated = tracker.getTotal();
    }

    EXPECT_EQ(allocated, 0U);
    EXPECT_EQ(frames, 64U * 512U);
    EXPECT_EQ(read, rendered);
}

// A mixer that keeps time without a device mixes the time of each update, and the tap hears it.
TEST_F(AudioTapTest, HearsTheTimeThatAMixerWithoutSoundKeeps) {
    Mixer timed({.device = false, .keepsTime = true, .sampleRate = kRate, .maxVoices = 4}, jobs);
    const std::shared_ptr<Tap> tap = timed.openTap(kRate);
    timed.play(makeTone(toFrames(1.0F)));
    timed.update(0.1F);
    EXPECT_EQ(tap->getAvailableFrames(), static_cast<std::size_t>(kRate / 10));
    const std::vector<float> heard = drain(*tap);
    EXPECT_NEAR(*std::ranges::max_element(heard), 0.5F, 0.01F);
}

// The output of a platform that the host gives the mixer, such as the page of a browser or a console, reads the mix on its own thread, and the tap hears the same frames in the same order.
// The output waits until the tap is open and the voice plays, and then plays fewer frames than the tap holds, so the tap hears the first frame of the voice and loses none, however late the test thread runs. The positions of the voice appear once in what the output played and place the whole stretch that the tap heard.
TEST_F(AudioTapTest, HearsWhatTheOutputOfThePlatformPlays) {
    constexpr int kPeriods = 40;
    constexpr std::size_t kHeardFrames = std::size_t{kPeriods} * kPeriod;
    std::vector<float> heard;
    recording.allow(0);
    {
        Mixer pulled({.device = true, .sampleRate = kRate, .output = recording.getClient()}, jobs);
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (pulled.isOutputOpening() && std::chrono::steady_clock::now() < deadline) {
            pulled.update(0.0F);
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        ASSERT_TRUE(pulled.isOutputAvailable());
        const std::shared_ptr<Tap> tap = pulled.openTap(kRate);
        pulled.play(decode(makePositions(kRate * 4)), {.bus = Mixer::kMusic});
        pulled.update(0.0F);
        recording.allow(kPeriods);
        while (tap->getAvailableFrames() < kHeardFrames && std::chrono::steady_clock::now() < deadline) {
            pulled.update(0.0F);
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        // The device mixes the next period as soon as the output took one, so the tap may already hold a period that the output never asks for.
        ASSERT_GE(tap->getAvailableFrames(), kHeardFrames);
        heard.resize(kHeardFrames * tap->getChannels());
        ASSERT_EQ(tap->read(heard), kHeardFrames);

        // The tap hears each block when the mix makes it, and the output plays it in periods of its own afterwards, so the test waits until the record holds every frame that the tap heard.
        while (std::chrono::steady_clock::now() < deadline) {
            {
                const std::scoped_lock hold(playedMutex);
                if (std::ssize(played) >= std::ssize(heard) && findHeard(heard) != played.end()) {
                    break;
                }
            }

            pulled.update(0.0F);
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }

    const std::scoped_lock hold(playedMutex);
    const auto start = findHeard(heard);
    ASSERT_NE(start, played.end()) << "The output played every frame that the tap heard, in the same order.";
    EXPECT_TRUE(std::equal(heard.begin(), heard.end(), start));
}

// The audio thread of a platform can ask for a period while the engine stops its output, and the stream fills it with silence instead of leaving what the period held before.
TEST_F(AudioTapTest, FillsEveryPeriodThatItsOutputAsksForWhileItStops) {
    {
        Mixer pulled({.device = true, .sampleRate = kRate, .output = recording.getClient()}, jobs);
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (pulled.isOutputOpening() && std::chrono::steady_clock::now() < deadline) {
            pulled.update(0.0F);
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        ASSERT_TRUE(pulled.isOutputAvailable());
        pulled.play(makeTone(toFrames(1.0F)));
        pulled.update(0.0F);
    }

    const std::scoped_lock hold(playedMutex);
    ASSERT_FALSE(played.empty());
    EXPECT_TRUE(std::ranges::none_of(played, [](float sample) { return std::isnan(sample); }));
}

} // namespace haylen::audio
