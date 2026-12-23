#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <vector>

#include "haylen/audio/HrtfSet.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::audio {

// The responses of the ears of a head, generated from the model of a spherical head and taken from measured responses.
class HrtfSetTest : public ::testing::Test {
  protected:
    static constexpr std::uint32_t kRate = 48000;

    // The responses and the delays of the ears for one direction.
    struct Ears {
        std::vector<float> left;
        std::vector<float> right;
        HrtfSet::Delays delays{};
    };

    [[nodiscard]] static Ears hear(const HrtfSet& set, float azimuthDegrees, float elevationDegrees) {
        Ears ears{.left = std::vector<float>(set.getLength()), .right = std::vector<float>(set.getLength())};
        ears.delays = set.interpolate(math::Math::radians(azimuthDegrees), math::Math::radians(elevationDegrees), ears.left, ears.right);
        return ears;
    }

    [[nodiscard]] static double energy(const std::vector<float>& response) {
        double sum = 0.0;
        for (const float sample : response) {
            sum += static_cast<double>(sample) * static_cast<double>(sample);
        }

        return sum;
    }

    // Returns the frequency in hertz where the response is quietest between the two frequencies, in steps of 100 hertz.
    [[nodiscard]] static float findNotch(const std::vector<float>& response, float from, float to) {
        float notch = from;
        double quietest = std::numeric_limits<double>::infinity();
        for (float frequency = from; frequency <= to; frequency += 100.0F) {
            const double step = 2.0 * std::numbers::pi * frequency / kRate;
            double real = 0.0;
            double imaginary = 0.0;
            for (std::size_t index = 0; index < response.size(); ++index) {
                real += response[index] * std::cos(step * static_cast<double>(index));
                imaginary -= response[index] * std::sin(step * static_cast<double>(index));
            }

            const double magnitude = std::hypot(real, imaginary);
            if (magnitude < quietest) {
                quietest = magnitude;
                notch = frequency;
            }
        }

        return notch;
    }

    // A response that is silent before its onset and then decays.
    [[nodiscard]] static std::vector<float> makeResponse(std::size_t onset, float gain) {
        std::vector<float> response(32, 0.0F);
        response[onset] = gain;
        response[onset + 1] = gain * 0.5F;
        return response;
    }
};

TEST_F(HrtfSetTest, GeneratesAHeadWhoseFarEarHearsLaterAndQuieter) {
    const HrtfSet set = HrtfSet::generate(kRate);
    EXPECT_EQ(set.getSampleRate(), kRate);
    EXPECT_EQ(set.getLength(), 128U);
    EXPECT_GT(set.getResponseCount(), 400U);

    // The far ear hears a sound from the side about 0.7 milliseconds later and more than 10 decibels quieter.
    const Ears right = hear(set, 90.0F, 0.0F);
    EXPECT_NEAR(right.delays.left - right.delays.right, 0.00066F * kRate, 4.0F);
    EXPECT_GT(10.0 * std::log10(energy(right.right) / energy(right.left)), 10.0);

    const Ears left = hear(set, -90.0F, 0.0F);
    EXPECT_FLOAT_EQ(left.delays.left, right.delays.right);
    EXPECT_FLOAT_EQ(left.delays.right, right.delays.left);
    EXPECT_NEAR(energy(left.left), energy(right.right), energy(right.right) * 1.0e-4);

    // A sound ahead reaches both ears at once and as loud as the sound itself.
    const Ears ahead = hear(set, 0.0F, 0.0F);
    EXPECT_FLOAT_EQ(ahead.delays.left, ahead.delays.right);
    EXPECT_NEAR(energy(ahead.left), 1.0, 1.0e-3);
    EXPECT_NEAR(energy(ahead.right), 1.0, 1.0e-3);

    // A little to the right already lowers the left ear.
    const Ears aside = hear(set, 10.0F, 0.0F);
    EXPECT_GT(10.0 * std::log10(energy(aside.right) / energy(aside.left)), 2.0);
    EXPECT_LT(aside.delays.right, aside.delays.left);
}

TEST_F(HrtfSetTest, MovesTheNotchOfTheOuterEarUpWithTheElevation) {
    const HrtfSet set = HrtfSet::generate(kRate);
    const float below = findNotch(hear(set, 0.0F, -40.0F).left, 5000.0F, 16000.0F);
    const float level = findNotch(hear(set, 0.0F, 0.0F).left, 5000.0F, 16000.0F);
    const float above = findNotch(hear(set, 0.0F, 60.0F).left, 5000.0F, 16000.0F);
    EXPECT_LT(below, level);
    EXPECT_LT(level, above);
    EXPECT_GT(above - below, 2000.0F);

    // Front and back differ by where the notch lies, so the same lateral angle still tells them apart.
    const float behind = findNotch(hear(set, 180.0F, 0.0F).left, 5000.0F, 16000.0F);
    EXPECT_GT(std::abs(behind - level), 1000.0F);
}

TEST_F(HrtfSetTest, AlignsMeasuredResponsesAndBlendsTheNearestDirections) {
    std::vector<HrtfSet::Response> responses;
    responses.push_back({.azimuth = -std::numbers::pi_v<float> / 2.0F, .left = makeResponse(4, 1.0F), .right = makeResponse(20, 0.25F)});
    responses.push_back({.azimuth = std::numbers::pi_v<float> / 2.0F, .left = makeResponse(20, 0.25F), .right = makeResponse(4, 1.0F)});
    responses.push_back({.azimuth = 0.0F, .left = makeResponse(10, 1.0F), .right = makeResponse(10, 1.0F)});
    const HrtfSet set(kRate, responses);
    EXPECT_EQ(set.getLength(), 32U);
    EXPECT_EQ(set.getResponseCount(), 3U);

    // Each ear keeps two samples before its onset and the delay of the rest, and the direction ahead plays as loud as the sound.
    const Ears ahead = hear(set, 0.0F, 0.0F);
    EXPECT_FLOAT_EQ(ahead.delays.left, 8.0F);
    EXPECT_FLOAT_EQ(ahead.delays.right, 8.0F);
    EXPECT_FLOAT_EQ(ahead.left[0], 0.0F);
    EXPECT_GT(ahead.left[2], 0.0F);
    EXPECT_NEAR(energy(ahead.left), 1.0, 1.0e-5);

    const Ears left = hear(set, -90.0F, 0.0F);
    EXPECT_FLOAT_EQ(left.delays.left, 2.0F);
    EXPECT_FLOAT_EQ(left.delays.right, 18.0F);
    EXPECT_NEAR(left.left[2] / left.right[2], 4.0F, 1.0e-4F);

    // Between two directions the responses and the delays lie between theirs.
    const Ears between = hear(set, -45.0F, 0.0F);
    EXPECT_GT(between.delays.left, 2.0F);
    EXPECT_LT(between.delays.left, 8.0F);
    EXPECT_GT(between.delays.right, 8.0F);
    EXPECT_LT(between.delays.right, 18.0F);
    EXPECT_LT(between.right[2], ahead.right[2]);
    EXPECT_GT(between.right[2], left.right[2]);
}

TEST_F(HrtfSetTest, RefusesResponsesThatCannotPlaceASound) {
    const auto make = [](std::uint32_t rate, std::vector<HrtfSet::Response> responses) { return HrtfSet(rate, std::move(responses)); };
    const HrtfSet::Response valid{.left = makeResponse(1, 1.0F), .right = makeResponse(1, 1.0F)};

    EXPECT_THROW(static_cast<void>(make(4000, {valid})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(make(kRate, {})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(make(kRate, {{.left = {}, .right = {}}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(make(kRate, {valid, {.left = {1.0F}, .right = {1.0F}}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(make(kRate, {{.left = makeResponse(1, 1.0F), .right = std::vector<float>(31, 0.0F)}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(make(kRate, {{.azimuth = std::numeric_limits<float>::infinity(), .left = valid.left, .right = valid.right}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(make(kRate, {{.left = makeResponse(1, std::numeric_limits<float>::quiet_NaN()), .right = valid.right}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(make(kRate, {{.left = std::vector<float>(32, 0.0F), .right = std::vector<float>(32, 0.0F)}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(make(kRate, {{.left = std::vector<float>(HrtfSet::kMaxLength + 1, 1.0F), .right = std::vector<float>(HrtfSet::kMaxLength + 1, 1.0F)}})), std::invalid_argument);
    EXPECT_NO_THROW(static_cast<void>(make(kRate, {{.left = makeResponse(1, 1.0F), .right = std::vector<float>(32, 0.0F)}})));
}

} // namespace haylen::audio
