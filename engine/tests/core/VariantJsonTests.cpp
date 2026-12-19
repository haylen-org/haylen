#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/core/VariantJson.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {

class VariantJsonTest : public ::testing::Test {
  public:
    enum class Gear : std::uint8_t {
        Low,
        High,
    };

    // The settings of a part as a file saves them, with an enum, a vector, a rotation, a color, an optional number and a value of any kind.
    struct Part {
        Gear gear = Gear::Low;
        math::Vec3 size{1.0F, 2.0F, 3.0F};
        math::Quat rotation = math::Quat::identity();
        math::Color tint = math::Color::white();
        std::optional<float> limit;
        Variant friction;

        static void describe(TypeBuilder<Part>& type);
    };

  protected:
    void SetUp() override {
        part = &registry.add<Part>();
    }

    [[nodiscard]] const TypeDescriptor::Property& property(std::string_view name) const {
        const TypeDescriptor::Property* found = part->findProperty(name);
        if (found == nullptr) {
            throw std::logic_error("The test type has no such property.");
        }

        return *found;
    }

    [[nodiscard]] static std::string messageOf(const auto& action) {
        try {
            action();
        } catch (const std::exception& error) {
            return error.what();
        }

        return {};
    }

    TypeRegistry registry;
    const TypeDescriptor* part = nullptr;
};

template <> struct EnumNames<VariantJsonTest::Gear> : EnumTable<VariantJsonTest::Gear> {
    static constexpr std::array<Entry, 2> kNames{{{"low", Value::Low}, {"high", Value::High}}};
};

void VariantJsonTest::Part::describe(TypeBuilder<Part>& type) {
    type.name("TestPart").field<&Part::gear>("gear").field<&Part::size>("size").field<&Part::rotation>("rotation").field<&Part::tint>("tint").field<&Part::limit>("limit").field<&Part::friction>("friction");
}

TEST_F(VariantJsonTest, ReadsAndWritesEveryJsonValueByItsOwnType) {
    const Json document = Json::parse(R"({"curve": [[0, 1.2], [0.5, 1]], "name": "tire", "on": true, "big": 18446744073709551615, "none": null})");
    const Variant value = VariantJson::read(document.at("curve"));
    ASSERT_EQ(value.getKind(), Variant::Kind::List);
    EXPECT_EQ(value.getList()[0].getList()[0].getKind(), Variant::Kind::Integer);
    EXPECT_EQ(value.getList()[0].getList()[1].getNumber(), 1.2);

    const Variant map = VariantJson::read(Json::parse(R"({"b": 2, "a": "one"})"));
    ASSERT_EQ(map.getKind(), Variant::Kind::Map);
    EXPECT_EQ(map.getKeys()[0], "a");
    EXPECT_EQ(VariantJson::write(map), Json::parse(R"({"a": "one", "b": 2})"));
    EXPECT_EQ(VariantJson::write(value), document.at("curve"));
    EXPECT_TRUE(VariantJson::read(document.at("none")).isNil());
    EXPECT_THROW((void)VariantJson::read(document.at("big")), std::invalid_argument);

    const Part target{};
    EXPECT_EQ(messageOf([&] { (void)VariantJson::write(Variant::of(&target)); }), "A reference to an object of the app has no form in a file.");
}

TEST_F(VariantJsonTest, ReadsAndWritesThePropertiesOfATypeByTheirKinds) {
    EXPECT_EQ(VariantJson::read(property("size"), Json::array({4, 5, 6})).getVec3(), (math::Vec3{4.0F, 5.0F, 6.0F}));
    EXPECT_EQ(VariantJson::read(property("rotation"), Json::array({0, 0, 0, 1})).getQuat(), math::Quat::identity());
    EXPECT_EQ(VariantJson::read(property("tint"), Json::array({1, 0, 0, 1})).getColor(), (math::Color{1.0F, 0.0F, 0.0F, 1.0F}));
    EXPECT_TRUE(VariantJson::read(property("limit"), nullptr).isNil());
    EXPECT_EQ(VariantJson::read(property("friction"), 0.8).getNumber(), 0.8);
    EXPECT_EQ(VariantJson::read(property("friction"), Json::array({Json::array({0, 1})})).getKind(), Variant::Kind::List);

    Part object;
    part->write(&object, property("gear"), VariantJson::read(property("gear"), "high"));
    EXPECT_EQ(object.gear, Gear::High);
    EXPECT_EQ(VariantJson::write(property("gear"), part->read(&object, property("gear"))), "high");
    EXPECT_EQ(VariantJson::write(property("size"), part->read(&object, property("size"))), Json::array({1.0F, 2.0F, 3.0F}));
}

TEST_F(VariantJsonTest, RefusesAValueOfAnotherShapeWithTheNameOfTheProperty) {
    EXPECT_EQ(messageOf([this] { (void)VariantJson::read(property("size"), Json::array({1, 2})); }), "The property \"size\" of \"TestPart\" takes an array of three numbers.");
    EXPECT_EQ(messageOf([this] { (void)VariantJson::read(property("gear"), true); }), "The property \"gear\" of \"TestPart\" takes one of the names of its values.");
    EXPECT_EQ(messageOf([this] { (void)VariantJson::read(property("tint"), "red"); }), "The property \"tint\" of \"TestPart\" takes an array of the four numbers red, green, blue and alpha of a color.");
}

} // namespace haylen::core
