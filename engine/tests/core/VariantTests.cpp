#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>

#include "haylen/core/Variant.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::core {

TEST(VariantTest, HoldsOneValueOfEachKind) {
    EXPECT_TRUE(Variant().isNil());
    EXPECT_EQ(Variant::of(true).getKind(), Variant::Kind::Bool);
    EXPECT_EQ(Variant::of(7).getInteger(), 7);
    EXPECT_EQ(Variant::of(0.5F).getNumber(), 0.5);
    EXPECT_EQ(Variant::of(std::string("text")).getString(), "text");
    EXPECT_EQ(Variant::of(math::Vec3{1.0F, 2.0F, 3.0F}).getVec3(), (math::Vec3{1.0F, 2.0F, 3.0F}));
    EXPECT_EQ(Variant::of(math::Vec4{1.0F, 2.0F, 3.0F, 4.0F}).getVec4(), (math::Vec4{1.0F, 2.0F, 3.0F, 4.0F}));
    EXPECT_EQ(Variant::of(math::Quat::identity()).getQuat(), math::Quat::identity());
    EXPECT_EQ(Variant::of(math::Color::black()).getColor(), math::Color::black());

    math::Vec3 target;
    const Variant object = Variant::of(&target);
    EXPECT_EQ(object.getKind(), Variant::Kind::Object);
    EXPECT_EQ(object.to<const math::Vec3*>(), &target);
    EXPECT_THROW((void)object.to<const math::Vec4*>(), std::invalid_argument);

    EXPECT_TRUE(Variant::of(std::optional<float>()).isNil());
    EXPECT_EQ(Variant::of(std::optional<float>(2.0F)).getNumber(), 2.0);
    EXPECT_EQ(Variant().to<std::optional<float>>(), std::nullopt);
    EXPECT_EQ(Variant::fromNumber(3.0).to<std::optional<float>>(), 3.0F);
}

// Scripts and files do not tell an integer from a number, so each reads the other where no value is lost.
TEST(VariantTest, ReadsIntegersAndNumbersAsEachOther) {
    EXPECT_EQ(Variant::fromInteger(3).getNumber(), 3.0);
    EXPECT_EQ(Variant::fromNumber(4.0).getInteger(), 4);
    EXPECT_EQ(Variant::fromNumber(4.0).to<std::uint8_t>(), 4U);
    EXPECT_THROW((void)Variant::fromNumber(4.5).getInteger(), std::invalid_argument);
    EXPECT_THROW((void)Variant::fromNumber(1e30).getInteger(), std::invalid_argument);
    EXPECT_THROW((void)Variant::fromInteger(300).to<std::uint8_t>(), std::invalid_argument);
    EXPECT_THROW((void)Variant::of(std::numeric_limits<std::uint64_t>::max()), std::invalid_argument);
}

TEST(VariantTest, NamesTheKindItHoldsWhenReadAsAnother) {
    try {
        (void)Variant::fromString("wide").getNumber();
        FAIL() << "A string reads as a number.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "Expected a value of the kind \"number\", but got one of the kind \"string\".");
    }

    EXPECT_EQ(Variant::kindName(Variant::Kind::Vec2), "vec2");
    EXPECT_EQ(Variant::kindFromName("color"), Variant::Kind::Color);
    EXPECT_FALSE(Variant::kindFromName("table").has_value());
}

} // namespace haylen::core
