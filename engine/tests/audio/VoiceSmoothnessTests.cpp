#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <numbers>
#include <utility>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "haylen/audio/Effect.hpp"
#include "haylen/audio/Mixer.hpp"
#include "support/TestFiles.hpp"

namespace haylen::audio {

// Reads the samples that a voice gives while the app changes it, where a step between two samples is a click.
class VoiceSmoothnessTest : public MixerFixture {
  protected:
    static constexpr std::size_t kBlock = 480;

    // Runs an action on the mixing thread while a block is being mixed, the way the frame thread of an app acts beside the audio thread.
    class Interrupter final : public Effect {
      public:
        explicit Interrupter(std::function<void()> value) : action(std::move(value)) {}

        [[nodiscard]] float getTail() const noexcept override {
            return 0.0F;
        }

      private:
        void prepare(std::uint32_t, std::uint32_t count) override {
            channels = count;
        }

        void process(const float* input, float* output, std::uint32_t frames) noexcept override {
            std::copy_n(input, static_cast<std::size_t>(frames) * channels, output);
            if (armed) {
                armed = false;
                action();
            }
        }

        std::function<void()> action;
        std::uint32_t channels = 0;

      public:
        bool armed = false;
    };

    // The largest step that the samples of a sine take by themselves.
    [[nodiscard]] static float getSineStep(float frequency, float amplitude) {
        return amplitude * 2.0F * std::numbers::pi_v<float> * frequency / static_cast<float>(kRate);
    }

    // Returns the amplitude of the frequency in the samples.
    [[nodiscard]] static double measure(const std::vector<float>& samples, double frequency) {
        double real = 0.0;
        double imaginary = 0.0;
        for (std::size_t index = 0; index < samples.size(); ++index) {
            const double angle = 2.0 * std::numbers::pi * frequency * static_cast<double>(index) / static_cast<double>(kRate);
            const double window = 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * static_cast<double>(index) / static_cast<double>(samples.size()));
            real += static_cast<double>(samples[index]) * window * std::cos(angle);
            imaginary += static_cast<double>(samples[index]) * window * std::sin(angle);
        }

        return 4.0 * std::sqrt(real * real + imaginary * imaginary) / static_cast<double>(samples.size());
    }

    [[nodiscard]] static float findLargestStep(const std::vector<float>& samples) {
        float step = 0.0F;
        for (std::size_t frame = 1; frame < samples.size(); ++frame) {
            step = std::max(step, std::abs(samples[frame] - samples[frame - 1]));
        }

        return step;
    }

    // Mixes a second in blocks and changes the voice before each frame of an app at 60 frames per second, and returns the left channel.
    std::vector<float> renderFrames(const std::function<void(float)>& change) {
        std::vector<float> samples;
        for (int frame = 1; frame <= 60; ++frame) {
            change(static_cast<float>(frame) / 60.0F);
            const std::vector<float> part = renderLeft(toFrames(1.0F / 60.0F));
            samples.insert(samples.end(), part.begin(), part.end());
        }

        return samples;
    }
};

// A tween moves the volume or the pan once in a frame, and the samples between two frames glide.
TEST_F(VoiceSmoothnessTest, GlidesTheVolumeAndThePan) {
    const Mixer::VoiceId voice = mixer.play(makeTone(toFrames(1.0F)), {.loop = true});
    peak(kBlock);
    EXPECT_LT(findLargestStep(renderFrames([this, voice](float share) { mixer.setVolume(voice, 1.0F - share); })), 0.0001F);

    mixer.setVolume(voice, 1.0F);
    peak(4800);
    EXPECT_LT(findLargestStep(renderFrames([this, voice](float share) { mixer.setPan(voice, share); })), 0.0001F);
    EXPECT_NEAR(peak(kBlock), 0.5F, 0.001F) << "The right channel keeps the volume of the voice.";
}

// The pause falls while a block is being mixed, as it does on a device that is busy most of the time.
TEST_F(VoiceSmoothnessTest, FadesAVoiceThatStopsWhileABlockIsMixed) {
    const Sound sine = makeSine(200.0F);
    float largest = 0.0F;
    for (int attempt = 0; attempt < 40; ++attempt) {
        Mixer::VoiceId voice = 0;
        const auto interrupter = std::make_shared<Interrupter>([this, &voice] { mixer.setPaused(voice, true); });
        voice = mixer.play(sine, {.loop = true, .effects = {interrupter}});
        peak(kBlock + static_cast<std::size_t>(attempt) * 7);
        interrupter->armed = true;
        largest = std::max(largest, findLargestStep(renderLeft(kBlock * 6)));
        EXPECT_EQ(peak(kBlock), 0.0F);
        mixer.stop(voice);
        mixer.update(0.0F);
    }

    EXPECT_LT(largest, getSineStep(200.0F, 0.5F) + 0.003F);
}

// A person drags the bar of a track, and the voice leaves the old place and enters the new one without a step.
TEST_F(VoiceSmoothnessTest, MovesTheCursorWithoutAClick) {
    const Mixer::VoiceId voice = mixer.play(makeSine(200.0F), {.loop = true});
    float largest = 0.0F;
    for (int seek = 0; seek < 20; ++seek) {
        peak(kBlock + static_cast<std::size_t>(seek) * 13);
        mixer.setCursor(voice, static_cast<float>(seek % 7) * 0.0123F);
        largest = std::max(largest, findLargestStep(renderLeft(kBlock * 5)));
    }

    EXPECT_LT(largest, getSineStep(200.0F, 0.5F) + 0.006F);
}

// Most music files hold 44100 samples a second, and the mix 48000. What the resampler adds to a high tone is heard as a whistle that belongs to no instrument.
TEST_F(VoiceSmoothnessTest, ResamplesAHighToneWithoutItsImage) {
    constexpr double kFileRate = 44100.0;
    constexpr double kTone = 15000.0;
    std::vector<float> samples(44100);
    for (std::size_t index = 0; index < samples.size(); ++index) {
        samples[index] = 0.5F * static_cast<float>(std::sin(2.0 * std::numbers::pi * kTone * static_cast<double>(index) / kFileRate));
    }

    mixer.play(decode(test::TestFiles::wav(44100, 1, samples)), {.loop = true});
    peak(4800);
    const std::vector<float> mixed = renderLeft(24000);
    const double tone = measure(mixed, kTone);
    const double image = measure(mixed, 48000.0 - (kFileRate - kTone));
    EXPECT_NEAR(20.0 * std::log10(tone / 0.5), 0.0, 1.0) << "The tone keeps its level.";
    EXPECT_LT(20.0 * std::log10(image / tone), -60.0);
}

} // namespace haylen::audio
