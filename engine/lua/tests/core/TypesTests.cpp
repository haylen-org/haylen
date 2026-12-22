#include <gtest/gtest.h>

#include "haylen/core/Engine.hpp"
#include "haylen/core/ProcessMode.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Vec2.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::core {

class TypesTest : public ::testing::Test {
  protected:
    class Probe {
      public:
        virtual ~Probe() = default;

        [[nodiscard]] float getRadius() const noexcept {
            return radius;
        }
        void setRadius(float value) noexcept {
            radius = value;
        }
        void reset() noexcept {
            radius = 1.0F;
        }

        static void describe(haylen::core::TypeBuilder<Probe>& type) {
            // clang-format off
            type.name("TestProbe")
                .property<&Probe::getRadius, &Probe::setRadius>("radius", {.flags = {.animate = true, .inspect = true}, .range = haylen::core::TypeDescriptor::Range{.min = 0.0, .max = 10.0}, .unit = "meters", .defaultValue = haylen::core::Variant::fromNumber(1.0), .group = "Reach", .hint = "How far the probe reaches."})
                .field<&Probe::mode>("mode", {.defaultValue = haylen::core::Variant::fromString("pausable")})
                .method<&Probe::reset>("reset");
            // clang-format on
        }

        haylen::core::ProcessMode mode = haylen::core::ProcessMode::Pausable;

      private:
        float radius = 1.0F;
    };

    class Beacon final : public Probe {
      public:
        haylen::math::Vec2 position{};

        static void describe(haylen::core::TypeBuilder<Beacon>& type) {
            type.name("TestBeacon").base<Probe>().field<&Beacon::position>("position", {.flags = {.serialize = true}});
        }
    };

    struct Pinged {
        int count = 0;

        static void describe(haylen::core::TypeBuilder<Pinged>& type) {
            type.name("TestPinged").category(haylen::core::TypeDescriptor::Category::Event).field<&Pinged::count>("count");
        }
    };

    void SetUp() override {
        haylen::core::TypeRegistry& types = fixture.engine().getTypes();
        types.add<Probe>();
        types.add<Beacon>();
        types.add<Pinged>();
        fixture.runLua("types = require('haylen.types')");
    }

    test::LuaFixture fixture;
};

TEST_F(TypesTest, ListsTheRegisteredTypes) {
    EXPECT_EQ(fixture.lua("local found = {} for _, name in ipairs(types.list()) do if name:find('^Test') then found[#found + 1] = name end end return table.concat(found, ' ')"), "TestProbe TestBeacon TestPinged");
}

TEST_F(TypesTest, DescribesATypeWithItsPropertiesAndMethods) {
    EXPECT_EQ(fixture.lua("local probe = types.describe('TestProbe') local radius = probe.properties[1] return table.concat({probe.name, probe.category, radius.name, radius.kind, tostring(radius.animate), tostring(radius.inspect), tostring(radius.serialize), tostring(radius.readOnly), tostring(radius.nullable), radius.range.min .. '-' .. radius.range.max, radius.unit, probe.methods[1].name .. '/' .. probe.methods[1].arity}, ' ')"), "TestProbe object radius number true true false false false 0.0-10.0 meters reset/0");
    EXPECT_EQ(fixture.lua("local beacon = types.describe('TestBeacon') return beacon.base .. ' ' .. #beacon.properties .. ' ' .. beacon.properties[1].kind .. ' ' .. #beacon.methods"), "TestProbe 1 vec2 0");
    EXPECT_EQ(fixture.lua("local pinged = types.describe('TestPinged') return pinged.category .. ' ' .. pinged.eventName .. ' ' .. tostring(pinged.base)"), "event testPinged nil");
    EXPECT_EQ(fixture.lua("return tostring(types.describe('Missing'))"), "nil");
}

// A property tells scripts its default, its group and its hint, and an enum the names of its values, so a tool of a script lays out and resets the properties as a tool of C++ does.
TEST_F(TypesTest, DescribesTheDefaultsGroupsHintsAndOptionsOfProperties) {
    EXPECT_EQ(fixture.lua("local radius = types.describe('TestProbe').properties[1] return radius.defaultValue .. ' ' .. radius.group .. ' ' .. radius.hint .. ' ' .. tostring(radius.options)"), "1.0 Reach How far the probe reaches. nil");
    EXPECT_EQ(fixture.lua("local mode = types.describe('TestProbe').properties[2] return mode.kind .. ' ' .. mode.defaultValue .. ' ' .. table.concat(mode.options, ',') .. ' ' .. tostring(mode.group) .. ' ' .. tostring(mode.hint)"), "enum pausable inherit,pausable,whenPaused,always,disabled nil nil");
    EXPECT_EQ(fixture.lua("return tostring(types.describe('TestBeacon').properties[1].defaultValue)"), "nil");
}

} // namespace haylen::lua::core
