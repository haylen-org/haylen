#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <limits>

#include "haylen/platform/TextCurve.hpp"

namespace haylen::platform {

TEST(TextCurveTest, DrawsTextAtItsSizeByDefault) {
    const TextCurve curve;
    EXPECT_FLOAT_EQ(curve.apply(TextCurve::Family::Body, 17.0F), 17.0F);
    EXPECT_FLOAT_EQ(curve.apply(TextCurve::Family::Display, 4.0F), 4.0F);
    EXPECT_FLOAT_EQ(curve.apply(TextCurve::Family::Caption, 200.0F), 200.0F);
    EXPECT_FLOAT_EQ(curve.getFactor(), 1.0F);
}

TEST(TextCurveTest, GrowsEverySizeOfEveryFamilyAlikeWhenUniform) {
    const TextCurve curve = TextCurve::uniform(1.5F);
    EXPECT_FLOAT_EQ(curve.getFactor(), 1.5F);
    for (const TextCurve::Family family : core::EnumNames<TextCurve::Family>::values()) {
        EXPECT_FLOAT_EQ(curve.apply(family, 6.0F), 9.0F);
        EXPECT_FLOAT_EQ(curve.apply(family, 15.0F), 22.5F);
        EXPECT_FLOAT_EQ(curve.apply(family, 120.0F), 180.0F);
    }

    // A factor that is no size keeps text at its size.
    EXPECT_EQ(TextCurve::uniform(0.0F), TextCurve());
    EXPECT_EQ(TextCurve::uniform(-2.0F), TextCurve());
    EXPECT_EQ(TextCurve::uniform(std::numeric_limits<float>::quiet_NaN()), TextCurve());
    EXPECT_EQ(TextCurve::uniform(std::numeric_limits<float>::infinity()), TextCurve());
}

// A curve that grows large text less than small text, as Android does from version 14, takes the line between two samples and the ratio of the nearest sample outside them.
TEST(TextCurveTest, FollowsTheSamplesOfAFamily) {
    TextCurve curve;
    for (std::size_t sample = 0; sample < TextCurve::kSampleSizes.size(); ++sample) {
        const float size = TextCurve::kSampleSizes[sample];
        curve.setSize(TextCurve::Family::Body, sample, size < 20.0F ? size * 2.0F : size + 20.0F);
    }

    EXPECT_FLOAT_EQ(curve.getSize(TextCurve::Family::Body, 4), 32.0F);
    EXPECT_FLOAT_EQ(curve.getFactor(), 2.0F);
    EXPECT_FLOAT_EQ(curve.apply(TextCurve::Family::Body, 13.0F), 26.0F);
    EXPECT_FLOAT_EQ(curve.apply(TextCurve::Family::Body, 19.0F), 38.0F);
    EXPECT_FLOAT_EQ(curve.apply(TextCurve::Family::Body, 22.0F), 42.0F);
    EXPECT_FLOAT_EQ(curve.apply(TextCurve::Family::Body, 4.0F), 8.0F);
    EXPECT_FLOAT_EQ(curve.apply(TextCurve::Family::Body, 200.0F), 240.0F);
    EXPECT_TRUE(std::isnan(curve.apply(TextCurve::Family::Body, std::numeric_limits<float>::quiet_NaN())));

    // Every other family keeps its own samples.
    EXPECT_FLOAT_EQ(curve.apply(TextCurve::Family::Caption, 13.0F), 13.0F);

    // A size that is no size keeps the size of its sample.
    curve.setSize(TextCurve::Family::Body, 4, -1.0F);
    EXPECT_FLOAT_EQ(curve.getSize(TextCurve::Family::Body, 4), 16.0F);
}

TEST(TextCurveTest, NamesEveryFamily) {
    for (const auto& [name, family] : core::EnumNames<TextCurve::Family>::kNames) {
        EXPECT_EQ(core::EnumNames<TextCurve::Family>::name(family), name);
        EXPECT_EQ(core::EnumNames<TextCurve::Family>::fromName(name), family);
    }

    EXPECT_EQ(core::EnumNames<TextCurve::Family>::fromName("headline"), TextCurve::Family::Headline);
    EXPECT_FALSE(core::EnumNames<TextCurve::Family>::fromName("Body").has_value());
}

} // namespace haylen::platform
