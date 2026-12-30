#include <gtest/gtest.h>

#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <stdexcept>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/audio/HrtfSet.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/platform/AudioRouteProvider.hpp"
#include "haylen/platform/Event.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::audio {

// Places positional voices around the head of a listener on headphones through the responses of the ears.
class BinauralTest : public MixerFixture {
  protected:
    // The frames that each ear of a stereo mix heard.
    struct Ears {
        std::vector<float> left;
        std::vector<float> right;
    };

    // A route of the platform that opens every channel itself, whose headphones the test plugs and unplugs.
    class TestRoute final : public platform::AudioRouteProvider {
      public:
        [[nodiscard]] std::uint32_t getChannels() noexcept override {
            return 0;
        }
        void request(std::uint32_t) override {}
        [[nodiscard]] std::uint32_t getChanges() noexcept override {
            return 0;
        }
        [[nodiscard]] platform::AudioRouteClient::Headphones getHeadphones() noexcept override {
            return headphones.load();
        }

        std::atomic<platform::AudioRouteClient::Headphones> headphones = platform::AudioRouteClient::Headphones::Connected;
    };

    static constexpr float kSilent = 1.0e-6F;

    // Updates the mixer as a frame does and mixes the frames.
    [[nodiscard]] static Ears hear(Mixer& target, std::size_t frames) {
        std::vector<float> samples(frames * 2);
        target.update(0.0F);
        target.render(samples);
        Ears ears{.left = std::vector<float>(frames), .right = std::vector<float>(frames)};
        for (std::size_t frame = 0; frame < frames; ++frame) {
            ears.left[frame] = samples[frame * 2];
            ears.right[frame] = samples[frame * 2 + 1];
        }

        return ears;
    }

    // The mixer renders ahead in small periods, so a change reaches the ears a period later.
    static void settle(Mixer& target, std::size_t frames) {
        std::vector<float> samples(frames * 2);
        target.update(0.0F);
        target.render(samples);
    }

    [[nodiscard]] static std::size_t findOnset(const std::vector<float>& ear) {
        std::size_t frame = 0;
        while (frame < ear.size() && std::abs(ear[frame]) < 1.0e-3F) {
            ++frame;
        }

        return frame;
    }

    [[nodiscard]] static double energy(const std::vector<float>& ear) {
        double sum = 0.0;
        for (const float sample : ear) {
            sum += static_cast<double>(sample) * static_cast<double>(sample);
        }

        return sum;
    }

    // The magnitude of the frequency in the frames, a whole number of its periods.
    [[nodiscard]] static double magnitude(const std::vector<float>& ear, float frequency) {
        const double step = 2.0 * std::numbers::pi * frequency / kRate;
        double real = 0.0;
        double imaginary = 0.0;
        for (std::size_t index = 0; index < ear.size(); ++index) {
            real += ear[index] * std::cos(step * static_cast<double>(index));
            imaginary -= ear[index] * std::sin(step * static_cast<double>(index));
        }

        return std::hypot(real, imaginary) / static_cast<double>(ear.size());
    }

    [[nodiscard]] static Emitter at(float x, float y, float z) {
        return {.space = Emitter::Space::World, .position = {x, y, z}};
    }
};

TEST_F(BinauralTest, PlaysAVoiceOnTheRightEarlierAndLouderInTheRightEar) {
    mixer.setHeadphones(Mixer::Headphones::Connected);
    EXPECT_EQ(mixer.getHeadphones(), Mixer::Headphones::Connected);
    mixer.play(makeImpulse(toFrames(0.1F)), {.emitter = at(2.0F, 0.0F, 0.0F)});

    const Ears ears = hear(mixer, 2048);
    const std::size_t left = findOnset(ears.left);
    const std::size_t right = findOnset(ears.right);
    ASSERT_LT(left, ears.left.size());
    EXPECT_GT(left, right + 20);
    EXPECT_GT(10.0 * std::log10(energy(ears.right) / energy(ears.left)), 10.0);
}

TEST_F(BinauralTest, PansToTheSpeakersUnlessHeadphonesPlayTheMixOrTheVoiceAsks) {
    mixer.setHeadphones(Mixer::Headphones::Disconnected);
    const Mixer::VoiceId voice = mixer.play(makeTone(toFrames(1.0F)), {.loop = true, .emitter = at(2.0F, 0.0F, 0.0F)});
    EXPECT_EQ(mixer.getPanningModel(voice), Mixer::PanningModel::Inherit);
    EXPECT_EQ(mixer.getBusPanningModel(Mixer::kMaster), Mixer::PanningModel::Inherit);

    // Without headphones the voice pans fully to the right speaker, which leaves the left one silent.
    settle(mixer, 2048);
    EXPECT_LT(energy(hear(mixer, 1024).left), kSilent);

    mixer.setPanningModel(voice, Mixer::PanningModel::Hrtf);
    settle(mixer, 2048);
    EXPECT_GT(energy(hear(mixer, 1024).left), kSilent);

    // A voice that played binaural pans back through the same balance, which leaves the far ear of headphones its share.
    mixer.setPanningModel(voice, Mixer::PanningModel::Inherit);
    mixer.setBusPanningModel(Mixer::kSfx, Mixer::PanningModel::Speakers);
    mixer.setHeadphones(Mixer::Headphones::Connected);
    settle(mixer, 2048);
    const Ears balanced = hear(mixer, 1024);
    EXPECT_NEAR(std::sqrt(energy(balanced.left) / energy(balanced.right)), Mixer::kFarEarGain, 1.0e-3);

    mixer.setBusPanningModel(Mixer::kSfx, Mixer::PanningModel::Inherit);
    settle(mixer, 2048);
    EXPECT_GT(energy(hear(mixer, 1024).left), kSilent);
}

TEST_F(BinauralTest, MovesAVoiceAroundTheHeadWithoutClicks) {
    mixer.setHeadphones(Mixer::Headphones::Connected);
    const Mixer::VoiceId voice = mixer.play(makeSine(500.0F), {.loop = true, .emitter = at(0.0F, 0.0F, -2.0F)});

    float largestStep = 0.0F;
    float previous = 0.0F;
    for (int step = 0; step < 200; ++step) {
        const float angle = static_cast<float>(step) * 0.1F;
        mixer.setPosition(voice, math::Vec3{2.0F * std::sin(angle), std::sin(angle * 0.3F), -2.0F * std::cos(angle)});
        mixer.update(256.0F / kRate);
        const Ears ears = hear(mixer, 256);
        for (const float sample : ears.left) {
            ASSERT_TRUE(std::isfinite(sample));
            largestStep = std::max(largestStep, std::abs(sample - previous));
            previous = sample;
        }
    }

    // A sine of 500 hertz at half the full scale moves by at most 0.033 between two frames, and the ear facing it lifts it a few times.
    EXPECT_LT(largestStep, 0.2F);
}

TEST_F(BinauralTest, PlaysTheQuietVoicesBeyondTheBinauralVoicesAsABalance) {
    Mixer limited{{.device = false, .sampleRate = kRate, .maxVoices = 8, .maxBinauralVoices = 1}, jobs};
    limited.setHeadphones(Mixer::Headphones::Connected);
    limited.play(makeSine(1000.0F), {.loop = true, .emitter = at(-2.0F, 0.0F, 0.0F)});
    const Mixer::VoiceId quiet = limited.play(makeSine(3000.0F, 0.1F), {.loop = true, .emitter = at(2.0F, 0.0F, 0.0F)});
    limited.update(0.01F);

    // Only a balance leaves the far ear exactly its share, first of the quiet voice on the right and then of the one on the left, which the quiet one passes.
    settle(limited, 4800);
    Ears ears = hear(limited, 4800);
    EXPECT_NEAR(magnitude(ears.left, 3000.0F) / magnitude(ears.right, 3000.0F), Mixer::kFarEarGain, 1.0e-3);
    EXPECT_GT(std::abs(magnitude(ears.right, 1000.0F) / magnitude(ears.left, 1000.0F) - Mixer::kFarEarGain), 1.0e-2);

    limited.setVolume(quiet, 20.0F);
    limited.update(0.01F);
    settle(limited, 4800);
    ears = hear(limited, 4800);
    EXPECT_GT(std::abs(magnitude(ears.left, 3000.0F) / magnitude(ears.right, 3000.0F) - Mixer::kFarEarGain), 1.0e-2);
    EXPECT_NEAR(magnitude(ears.right, 1000.0F) / magnitude(ears.left, 1000.0F), Mixer::kFarEarGain, 1.0e-3);
}

TEST_F(BinauralTest, PlaysTheResponsesThatTheAppGivesToTheVoicesThatStartAfterwards) {
    std::vector<float> left(16, 0.0F);
    left[0] = 1.0F;
    const auto set = std::make_shared<const HrtfSet>(kRate, std::vector<HrtfSet::Response>{{.left = left, .right = std::vector<float>(16, 0.0F)}});
    EXPECT_THROW(mixer.setHrtfSet(std::make_shared<const HrtfSet>(44100, std::vector<HrtfSet::Response>{{.left = left, .right = left}})), std::invalid_argument);

    mixer.setHrtfSet(set);
    EXPECT_EQ(mixer.getHrtfSet(), set);
    mixer.setHeadphones(Mixer::Headphones::Connected);
    mixer.play(makeTone(toFrames(1.0F)), {.loop = true, .emitter = at(0.0F, 0.0F, -2.0F)});

    settle(mixer, 2048);
    const Ears ears = hear(mixer, 1024);
    EXPECT_GT(energy(ears.left), kSilent);
    EXPECT_LT(energy(ears.right), kSilent);

    mixer.setHrtfSet(nullptr);
    EXPECT_EQ(mixer.getHrtfSet(), nullptr);
}

// The audio plugin asks the route of the platform for the headphones when it starts, when the route changes and when the app becomes active, since the route moves without a word while the output of an app in the background stopped.
TEST_F(BinauralTest, FollowsTheHeadphonesThatTheRouteOfThePlatformReports) {
    TestRoute route;
    test::EngineFixture fixture({}, nullptr, {.audioRoute = route.getClient()});
    core::Engine& engine = fixture.engine();
    Mixer& audio = engine.getService<Audio>().getMixer();
    EXPECT_EQ(audio.getHeadphones(), Mixer::Headphones::Connected);

    route.headphones = Mixer::Headphones::Disconnected;
    audio.reportDeviceEvent(Mixer::DeviceEvent::RouteChanged);
    fixture.frames(1);
    EXPECT_EQ(audio.getHeadphones(), Mixer::Headphones::Disconnected);

    route.headphones = Mixer::Headphones::Connected;
    engine.handleEvent({.type = platform::Event::Type::FocusLost});
    EXPECT_EQ(audio.getHeadphones(), Mixer::Headphones::Disconnected);
    engine.handleEvent({.type = platform::Event::Type::FocusGained});
    EXPECT_EQ(audio.getHeadphones(), Mixer::Headphones::Connected);
}

} // namespace haylen::audio
