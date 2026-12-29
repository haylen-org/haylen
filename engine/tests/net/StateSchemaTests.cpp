#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/core/Variant.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/net/StateSchema.hpp"
#include "net/BitReader.hpp"
#include "net/BitWriter.hpp"
#include "net/StateField.hpp"

namespace haylen::net {

class StateSchemaTest : public ::testing::Test {
  protected:
    using Kind = StateSchema::FieldKind;

    // The value that another player reads after the field crossed the network, from the initial value of the field.
    static core::Variant carry(const StateSchema::Field& field, const core::Variant& value) {
        const StateField codec(field, "unit");
        std::vector<std::uint32_t> initial(codec.getWordCount());
        codec.quantizeInitial(initial);
        std::vector<std::uint32_t> words(codec.getWordCount());
        codec.quantize(value, words);

        BitWriter writer;
        codec.encode(writer, words, initial);
        EXPECT_LE(writer.getBitCount(), codec.getMaxBits());
        BitReader reader(writer.getBytes());
        std::vector<std::uint32_t> arrived = initial;
        codec.decode(reader, initial, arrived, true);
        EXPECT_EQ(arrived, words);
        return codec.restore(arrived);
    }

    void expectRefused(const StateSchema::Field& field) {
        EXPECT_THROW(schema.add({.name = "refused", .fields = {field}}), std::invalid_argument);
    }

    StateSchema schema;
};

TEST_F(StateSchemaTest, CarriesTheValuesOfEveryKind) {
    EXPECT_TRUE(carry({.name = "alive", .kind = Kind::Boolean}, core::Variant::fromBool(true)).getBool());
    EXPECT_EQ(carry({.name = "score", .kind = Kind::Integer}, core::Variant::fromInteger(-123456)).getInteger(), -123456);
    EXPECT_EQ(carry({.name = "score", .kind = Kind::Integer}, core::Variant::fromInteger(std::numeric_limits<std::int32_t>::max())).getInteger(), std::numeric_limits<std::int32_t>::max());
    EXPECT_EQ(carry({.name = "health", .kind = Kind::Integer, .min = 0.0, .max = 100.0}, core::Variant::fromInteger(100)).getInteger(), 100);
    EXPECT_EQ(carry({.name = "score", .kind = Kind::Integer}, core::Variant::fromInteger(std::numeric_limits<std::int32_t>::max() - 1)).getInteger(), std::numeric_limits<std::int32_t>::max() - 1);
    EXPECT_EQ(carry({.name = "speed"}, core::Variant::fromNumber(0.1)).getNumber(), static_cast<double>(0.1F));
    EXPECT_NEAR(carry({.name = "speed", .min = -10.0, .max = 10.0, .precision = 0.01}, core::Variant::fromNumber(3.14159)).getNumber(), 3.14, 0.0051);
    EXPECT_EQ(carry({.name = "speed", .min = -7.0, .max = 7.0, .precision = 0.3}, core::Variant::fromNumber(0.0)).getNumber(), 0.0);
    EXPECT_NEAR(carry({.name = "speed", .precision = 0.01}, core::Variant::fromNumber(-123456.789)).getNumber(), -123456.79, 0.0051);
    EXPECT_EQ(carry({.name = "title", .kind = Kind::String}, core::Variant::fromString("Olá, Haylen")).getString(), "Olá, Haylen");

    const math::Vec3 place = carry({.name = "position", .kind = Kind::Vec3, .min = -1000.0, .max = 1000.0, .precision = 0.01}, core::Variant::fromVec3({-1000.0F, 0.126F, 999.99F})).getVec3();
    EXPECT_FLOAT_EQ(place.x, -1000.0F);
    EXPECT_NEAR(place.y, 0.126F, 0.0051F);
    EXPECT_NEAR(place.z, 999.99F, 0.0051F);

    const math::Color color = carry({.name = "color", .kind = Kind::Color}, core::Variant::fromColor({0.0F, 0.5F, 1.0F, 0.25F})).getColor();
    EXPECT_EQ(color.r, 0.0F);
    EXPECT_NEAR(color.g, 0.5F, 0.002F);
    EXPECT_EQ(color.b, 1.0F);
    EXPECT_NEAR(color.a, 0.25F, 0.002F);
}

TEST_F(StateSchemaTest, KeepsARotationWithinItsPrecision) {
    const StateSchema::Field field{.name = "rotation", .kind = Kind::Quat, .precision = 0.01};
    for (int index = 0; index < 200; ++index) {
        const auto turn = static_cast<float>(index);
        const math::Quat rotation = math::Quat::fromEuler({turn * 0.37F, turn * 0.73F, turn * 1.31F}, math::Quat::EulerOrder::Yxz);
        const math::Quat arrived = carry(field, core::Variant::fromQuat(rotation)).getQuat();
        EXPECT_LE(math::Quat::angleBetween(rotation, arrived), 0.0101F);
    }
}

TEST_F(StateSchemaTest, StartsFromTheInitialValues) {
    // clang-format off
    const auto start = [](const StateSchema::Field& field) {
        const StateField codec(field, "unit");
        std::vector<std::uint32_t> words(codec.getWordCount());
        codec.quantizeInitial(words);
        return codec.restore(words);
    };
    // clang-format on

    EXPECT_FALSE(start({.name = "alive", .kind = Kind::Boolean}).getBool());
    EXPECT_EQ(start({.name = "level", .kind = Kind::Integer, .min = 1.0, .max = 9.0}).getInteger(), 1);
    EXPECT_EQ(start({.name = "color", .kind = Kind::Color}).getColor(), math::Color::white());
    EXPECT_EQ(start({.name = "rotation", .kind = Kind::Quat}).getQuat(), math::Quat::identity());
    EXPECT_EQ(start({.name = "health", .kind = Kind::Integer, .min = 0.0, .max = 100.0, .initial = core::Variant::fromInteger(100)}).getInteger(), 100);
    EXPECT_TRUE(start({.name = "title", .kind = Kind::String}).getString().empty());
}

TEST_F(StateSchemaTest, SmallChangesTakeFewBits) {
    const StateField codec({.name = "position", .kind = Kind::Vec3, .min = -1000.0, .max = 1000.0, .precision = 0.01}, "unit");
    std::vector<std::uint32_t> before(codec.getWordCount());
    std::vector<std::uint32_t> after(codec.getWordCount());
    codec.quantize(core::Variant::fromVec3({100.0F, 5.0F, -300.0F}), before);
    codec.quantize(core::Variant::fromVec3({100.05F, 5.0F, -300.08F}), after);

    BitWriter writer;
    codec.encode(writer, after, before);
    EXPECT_LE(writer.getBitCount(), 16U);
    EXPECT_EQ(codec.getMaxBits(), 60U);
}

TEST_F(StateSchemaTest, RefusesValuesThatTheFieldDoesNotTake) {
    EXPECT_THROW(carry({.name = "health", .kind = Kind::Integer, .min = 0.0, .max = 100.0}, core::Variant::fromInteger(101)), std::invalid_argument);
    EXPECT_THROW(carry({.name = "health", .kind = Kind::Integer}, core::Variant::fromString("full")), std::invalid_argument);
    EXPECT_THROW(carry({.name = "speed"}, core::Variant::fromNumber(std::nan(""))), std::invalid_argument);
    EXPECT_THROW(carry({.name = "speed"}, core::Variant::fromNumber(1e300)), std::invalid_argument);
    EXPECT_THROW(carry({.name = "title", .kind = Kind::String, .maxSize = 4}, core::Variant::fromString("Haylen")), std::invalid_argument);
}

TEST_F(StateSchemaTest, RefusesFieldsThatDoNotFitTheirKind) {
    expectRefused({.name = ""});
    expectRefused({.name = "alive", .kind = Kind::Boolean, .min = 0.0, .max = 1.0});
    expectRefused({.name = "speed", .min = 0.0});
    expectRefused({.name = "speed", .min = 5.0, .max = 5.0});
    expectRefused({.name = "speed", .min = 0.0, .max = 1e9, .precision = 0.001});
    expectRefused({.name = "speed", .precision = 0.0});
    expectRefused({.name = "tint", .kind = Kind::Color, .precision = 1e-12});
    expectRefused({.name = "score", .kind = Kind::Integer, .precision = 1.0});
    expectRefused({.name = "score", .kind = Kind::Integer, .min = 0.5, .max = 3.0});
    expectRefused({.name = "score", .kind = Kind::Integer, .interpolate = true});
    expectRefused({.name = "speed", .snapDistance = 2.0});
    expectRefused({.name = "title", .kind = Kind::String, .maxSize = 256});
    expectRefused({.name = "rotation", .kind = Kind::Quat, .precision = 2.0});
    expectRefused({.name = "health", .kind = Kind::Integer, .min = 0.0, .max = 100.0, .initial = core::Variant::fromInteger(-1)});
    EXPECT_TRUE(schema.getTypes().empty());
}

TEST_F(StateSchemaTest, RefusesTypesWithoutNamesOrPlaces) {
    const std::vector<StateSchema::Field> fields{{.name = "health", .kind = Kind::Integer}};
    EXPECT_EQ(schema.add({.name = "unit", .fields = fields}), 0U);
    EXPECT_EQ(schema.findType("unit"), std::optional<std::size_t>(0));
    EXPECT_EQ(schema.findType("tree"), std::nullopt);

    EXPECT_THROW(schema.add({.name = "unit", .fields = fields}), std::invalid_argument);
    EXPECT_THROW(schema.add({.name = "empty"}), std::invalid_argument);
    EXPECT_THROW(schema.add({.name = "twice", .fields = {fields[0], fields[0]}}), std::invalid_argument);
    EXPECT_THROW(schema.add({.name = "place", .fields = fields, .position = "health"}), std::invalid_argument);
    EXPECT_THROW(schema.add({.name = "far", .fields = fields, .radius = 10.0}), std::invalid_argument);
    EXPECT_THROW(schema.add({.name = "last", .fields = fields, .priority = 0.0}), std::invalid_argument);
}

TEST_F(StateSchemaTest, TheHashFollowsWhatDecidesTheBits) {
    schema.add({.name = "unit", .fields = {{.name = "speed", .min = 0.0, .max = 10.0}}});
    StateSchema same;
    same.add({.name = "unit", .fields = {{.name = "speed", .min = 0.0, .max = 10.0, .interpolate = false}}});
    StateSchema wider;
    wider.add({.name = "unit", .fields = {{.name = "speed", .min = 0.0, .max = 11.0}}});
    StateSchema moving;
    moving.add({.name = "unit", .fields = {{.name = "speed", .min = 0.0, .max = 10.0, .interpolate = true}}});
    StateSchema other;
    other.add({.name = "unit", .fields = {{.name = "speed", .min = 0.0, .max = 10.0, .initial = core::Variant::fromNumber(1.0)}}});

    EXPECT_EQ(schema.getHash(), same.getHash());
    EXPECT_NE(schema.getHash(), wider.getHash());
    EXPECT_NE(schema.getHash(), moving.getHash());
    EXPECT_NE(schema.getHash(), other.getHash());
}

} // namespace haylen::net
