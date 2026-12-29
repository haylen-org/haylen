#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "haylen/audio/Mixer.hpp"

namespace haylen::audio {

// Reads the samples that a voice gives while the app changes it, where a step between two samples is a click.
class VoiceSmoothnessTest : public MixerFixture {
  protected:
    static constexpr std::size_t kBlock = 480;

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

} // namespace haylen::audio
