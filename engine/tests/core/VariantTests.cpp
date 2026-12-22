#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"
#include "support/AllocationTracker.hpp"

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
    EXPECT_THROW(static_cast<void>(object.to<const math::Vec4*>()), std::invalid_argument);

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
    EXPECT_THROW(static_cast<void>(Variant::fromNumber(4.5).getInteger()), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Variant::fromNumber(1e30).getInteger()), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Variant::fromInteger(300).to<std::uint8_t>()), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Variant::of(std::numeric_limits<std::uint64_t>::max())), std::invalid_argument);
}

TEST(VariantTest, NamesTheKindItHoldsWhenReadAsAnother) {
    try {
        static_cast<void>(Variant::fromString("wide").getNumber());
        FAIL() << "A string reads as a number.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "Expected a value of the kind \"number\", but got one of the kind \"string\".");
    }

    EXPECT_EQ(core::EnumNames<Variant::Kind>::name(Variant::Kind::Vec2), "vec2");
    EXPECT_EQ(core::EnumNames<Variant::Kind>::fromName("color"), Variant::Kind::Color);
    EXPECT_FALSE(core::EnumNames<Variant::Kind>::fromName("table").has_value());
}

// A list keeps its values in order and a map keeps its values by key, in ascending order of the keys, and both compare by what they hold.
TEST(VariantTest, HoldsListsAndMapsOfValues) {
    const Variant list = Variant::fromList({Variant::fromInteger(3), Variant::fromString("gold"), Variant::fromList({Variant::fromBool(true)})});
    ASSERT_EQ(list.getKind(), Variant::Kind::List);
    ASSERT_EQ(list.getList().size(), 3U);
    EXPECT_EQ(list.getList()[1].getString(), "gold");
    EXPECT_TRUE(list.getList()[2].getList()[0].getBool());

    const Variant map = Variant::fromMap({{"score", Variant::fromInteger(10)}, {"level", Variant::fromInteger(3)}, {"path", list}});
    ASSERT_EQ(map.getKind(), Variant::Kind::Map);
    EXPECT_EQ(std::vector<std::string>(map.getKeys().begin(), map.getKeys().end()), (std::vector<std::string>{"level", "path", "score"}));
    const Variant* level = map.find("level");
    ASSERT_NE(level, nullptr);
    EXPECT_EQ(level->getInteger(), 3);
    EXPECT_EQ(map.find("lives"), nullptr);

    const Variant same = Variant::fromMap({{"path", list}, {"level", Variant::fromInteger(3)}, {"score", Variant::fromInteger(10)}});
    EXPECT_EQ(map, same);
    EXPECT_NE(map, Variant::fromMap({{"level", Variant::fromInteger(4)}}));
    EXPECT_TRUE(Variant::fromList({}).getList().empty());

    EXPECT_THROW(static_cast<void>(list.getKeys()), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(map.getList()), std::invalid_argument);
    try {
        static_cast<void>(Variant::fromMap({{"level", Variant::fromInteger(1)}, {"level", Variant::fromInteger(2)}}));
        FAIL() << "A map holds a key twice.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "A map holds the key \"level\" twice.");
    }

    EXPECT_EQ(core::EnumNames<Variant::Kind>::fromName("list"), Variant::Kind::List);
    EXPECT_EQ(core::EnumNames<Variant::Kind>::name(Variant::Kind::Map), "map");
}

// A vector of a type that a kind holds is a list, such as the points of a curve, and every item of a list that reads as a vector must be of its item type.
TEST(VariantTest, HoldsVectorsAsLists) {
    struct Unknown {};
    static_assert(Variant::kindOf<std::vector<math::Vec2>>() == Variant::Kind::List);
    static_assert(Variant::kindOf<std::vector<std::vector<float>>>() == Variant::Kind::List);
    static_assert(!Variant::kindOf<std::vector<Unknown>>().has_value());

    const std::vector<math::Vec2> curve{{0.0F, 1.0F}, {0.5F, 0.8F}, {1.0F, 0.6F}};
    const Variant list = Variant::of(curve);
    ASSERT_EQ(list.getKind(), Variant::Kind::List);
    EXPECT_EQ(list.getList()[2].getVec2(), (math::Vec2{1.0F, 0.6F}));
    EXPECT_EQ(list.to<std::vector<math::Vec2>>(), curve);
    EXPECT_EQ(Variant::fromList({Variant::fromInteger(2), Variant::fromNumber(0.5)}).to<std::vector<double>>(), (std::vector<double>{2.0, 0.5}));

    try {
        static_cast<void>(Variant::fromList({Variant::fromVec2({0.0F, 1.0F}), Variant::fromString("flat")}).to<std::vector<math::Vec2>>());
        FAIL() << "A list with a string reads as a list of points.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "Every item of the list must be a value of the kind \"vec2\", and item 2 is not. Expected a value of the kind \"vec2\", but got one of the kind \"string\".");
    }
    EXPECT_THROW(static_cast<void>(Variant::fromVec2({0.0F, 1.0F}).to<std::vector<math::Vec2>>()), std::invalid_argument);
}

// Tools copy values of every kind many times a frame, so only making a text, a list or a map allocates.
TEST(VariantTest, CopiesValuesWithoutAllocating) {
    const Variant list = Variant::fromList({Variant::fromNumber(1.0), Variant::fromString("a text longer than the inline room of a string")});
    const Variant map = Variant::fromMap({{"list", list}});

    const test::AllocationTracker tracker;
    for (int frame = 0; frame < 100; ++frame) {
        const Variant number = Variant::fromNumber(static_cast<double>(frame));
        const Variant vector = Variant::fromVec3({1.0F, 2.0F, 3.0F});
        const Variant copiedList = list;
        const Variant copiedMap = map;
        static_cast<void>(number.getNumber() + vector.getVec3().x);
        static_cast<void>(copiedList.getList()[0].getNumber());
        static_cast<void>(copiedMap.find("list"));
    }

    EXPECT_EQ(tracker.getTotal(), 0U);
}

// The C form of a list or a map is made with it, so handing one to the plugin contract copies nothing, and a value from C comes back the same.
TEST(VariantTest, CrossesTheContractWithListsAndMaps) {
    const Variant map = Variant::fromMap({{"tags", Variant::fromList({Variant::fromString("fast"), Variant::fromVec2({1.0F, 2.0F})})}, {"level", Variant::fromInteger(3)}});

    const HaylenVariant converted = ContractValues::toC(map);
    ASSERT_EQ(converted.kind, static_cast<std::uint32_t>(HAYLEN_VARIANT_MAP));
    ASSERT_EQ(converted.value.map.count, 2U);
    EXPECT_EQ(ContractValues::fromC(converted.value.map.keys[0]), "level");
    EXPECT_EQ(converted.value.map.values[1].kind, static_cast<std::uint32_t>(HAYLEN_VARIANT_LIST));
    EXPECT_EQ(converted.value.map.values[1].value.list.items, map.getValues()[1].getContractList().items);
    EXPECT_EQ(ContractValues::fromC(converted), map);

    math::Vec3 target;
    const Variant holding = Variant::fromList({Variant::fromList({Variant::of(&target)})});
    EXPECT_FALSE(holding.canCross());
    EXPECT_THROW(static_cast<void>(ContractValues::toC(holding)), ContractError);

    const HaylenString keys[] = {ContractValues::toC(std::string_view("level")), ContractValues::toC(std::string_view("level"))};
    const HaylenVariant values[] = {ContractValues::toC(Variant::fromInteger(1)), ContractValues::toC(Variant::fromInteger(2))};
    HaylenVariant twice{};
    twice.kind = HAYLEN_VARIANT_MAP;
    twice.value.map = {.keys = keys, .values = values, .count = 2};
    EXPECT_THROW(static_cast<void>(ContractValues::fromC(twice)), ContractError);
}

} // namespace haylen::core
