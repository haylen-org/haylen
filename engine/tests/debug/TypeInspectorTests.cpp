#include <gtest/gtest.h>

#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/ProcessMode.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/debug/Inspector.hpp"
#include "haylen/debug/TypeInspector.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::debug {

// A C++ app shows its objects in the inspector through the properties that their registered types mark with `inspect`.
class TypeInspectorTest : public ::testing::Test {
  protected:
    class Probe final {
      public:
        static void describe(core::TypeBuilder<Probe>& type) {
            type.name("TestProbe");
            type.property<&Probe::getSpeed, &Probe::setSpeed>("speed", {.flags = {.animate = true, .inspect = true}, .unit = "meters per second", .group = "Motion", .hint = "How fast the probe moves."});
            type.field<&Probe::mode>("mode", {.flags = {.inspect = true}});
            type.field<&Probe::name>("name", {.flags = {.inspect = true}});
            type.field<&Probe::alive>("alive", {.flags = {.inspect = true}});
            type.property<&Probe::getPosition>("position", {.flags = {.inspect = true}});
            type.field<&Probe::offset>("offset", {.flags = {.inspect = true}});
            type.field<&Probe::tint>("tint", {.flags = {.inspect = true}});
            type.field<&Probe::secret>("secret");
        }

        [[nodiscard]] double getSpeed() const noexcept {
            return speed;
        }
        void setSpeed(double value) {
            if (value < 0.0) {
                throw std::invalid_argument("A probe moves forward.");
            }

            speed = value;
        }
        [[nodiscard]] math::Vec2 getPosition() const noexcept {
            return {1.0F, 2.5F};
        }

        std::string name = "Scout";
        bool alive = true;
        math::Vec3 offset{0.0F, 0.3F, 0.0F};
        math::Color tint = math::Color::white();
        core::ProcessMode mode = core::ProcessMode::Pausable;
        int secret = 7;
        core::LifetimeSource lifetime;

      private:
        double speed = 2.5;
    };

    void SetUp() override {
        fixture.engine().getTypes().add<Probe>();
        plugin().watch("probe", probe, probe.lifetime.getLifetime());
    }

    [[nodiscard]] debug::DebugPlugin& plugin() {
        return fixture.engine().getService<debug::DebugPlugin>();
    }

    [[nodiscard]] TypeInspector& inspector() {
        return plugin().getInspector();
    }

    // Writes each entry at the path as `key:type:value`, with `:edit` and `:open` for what the inspector edits and opens.
    [[nodiscard]] std::string describe(std::string_view path) {
        const std::vector<std::string> keys = Inspector::splitPath(path);
        inspector().list(keys, listing);
        std::string text;
        for (const Inspector::Entry& entry : listing.entries) {
            text += (text.empty() ? "" : " ") + entry.key + ":" + entry.type + ":" + entry.value + (entry.editable ? ":edit" : "") + (entry.expandable ? ":open" : "");
        }

        return text;
    }

    test::EngineFixture fixture{{{"haylen.json", R"({"name": "Inspected", "identifier": "com.haylen.app.inspected", "debug": {"console": true}})"}}};
    Probe probe;
    Inspector::Listing listing;
};

TEST_F(TypeInspectorTest, ListsTheInspectedPropertiesOfWatchedObjects) {
    EXPECT_TRUE(describe("").ends_with(" worlds3d:worlds3d:Empty:open objects:objects:1 object:open")) << describe("");
    EXPECT_EQ(describe("objects"), "probe:TestProbe::open");
    EXPECT_EQ(describe("objects.probe"), "alive:boolean:true:edit mode:enum:pausable:edit name:string:Scout:edit offset:vec3:(0, 0.3, 0):edit position:vec2:(1, 2.5) speed:number:2.5:edit tint:color:(1, 1, 1, 1):edit");

    EXPECT_THROW(static_cast<void>(describe("objects.ghost")), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(describe("objects.probe.speed")), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(describe("scenes")), std::invalid_argument);
}

TEST_F(TypeInspectorTest, DescribesTheGroupHintUnitAndOptionsOfProperties) {
    static_cast<void>(describe("objects.probe"));
    ASSERT_EQ(listing.entries.size(), 7U);
    const core::Json mode = Inspector::describeEntry(listing.entries[1]);
    EXPECT_EQ(mode, (core::Json{{"key", "mode"}, {"type", "enum"}, {"value", "pausable"}, {"editable", true}, {"expandable", false}, {"options", {"inherit", "pausable", "whenPaused", "always", "disabled"}}}));
    const core::Json speed = Inspector::describeEntry(listing.entries[5]);
    EXPECT_EQ(speed, (core::Json{{"key", "speed"}, {"type", "number"}, {"value", "2.5"}, {"editable", true}, {"expandable", false}, {"group", "Motion"}, {"hint", "How fast the probe moves."}, {"unit", "meters per second"}}));

    static_cast<void>(describe("objects"));
    EXPECT_EQ(Inspector::describeEntry(listing.entries.front()), (core::Json{{"key", "probe"}, {"type", "TestProbe"}, {"value", ""}, {"editable", false}, {"expandable", true}}));
}

TEST_F(TypeInspectorTest, EditsPropertiesFromTextThroughTheirSetters) {
    inspector().set(Inspector::splitPath("objects.probe.speed"), "4.75");
    inspector().set(Inspector::splitPath("objects.probe.alive"), "false");
    inspector().set(Inspector::splitPath("objects.probe.name"), "Ranger");
    EXPECT_DOUBLE_EQ(probe.getSpeed(), 4.75);
    EXPECT_FALSE(probe.alive);
    EXPECT_EQ(probe.name, "Ranger");

    // A vector takes its numbers with or without the parentheses that the inspector shows, and a color takes its channels or its hexadecimal form.
    inspector().set(Inspector::splitPath("objects.probe.offset"), "(1, -2.5, 3)");
    EXPECT_EQ(probe.offset, (math::Vec3{1.0F, -2.5F, 3.0F}));
    inspector().set(Inspector::splitPath("objects.probe.offset"), "4,5,6");
    EXPECT_EQ(probe.offset, (math::Vec3{4.0F, 5.0F, 6.0F}));
    inspector().set(Inspector::splitPath("objects.probe.tint"), "0, 0.5, 1, 1");
    EXPECT_EQ(probe.tint, (math::Color{0.0F, 0.5F, 1.0F, 1.0F}));
    inspector().set(Inspector::splitPath("objects.probe.tint"), "#FF0000");
    EXPECT_EQ(probe.tint, (math::Color{1.0F, 0.0F, 0.0F, 1.0F}));

    EXPECT_THROW(inspector().set(Inspector::splitPath("objects.probe.offset"), "(1, 2)"), std::invalid_argument);
    EXPECT_THROW(inspector().set(Inspector::splitPath("objects.probe.offset"), "(1, 2, 3, 4)"), std::invalid_argument);
    EXPECT_THROW(inspector().set(Inspector::splitPath("objects.probe.speed"), "-1"), std::invalid_argument);
    EXPECT_THROW(inspector().set(Inspector::splitPath("objects.probe.speed"), "fast"), std::invalid_argument);
    EXPECT_THROW(inspector().set(Inspector::splitPath("objects.probe.alive"), "yes"), std::invalid_argument);
    EXPECT_THROW(inspector().set(Inspector::splitPath("objects.probe.position"), "3"), std::invalid_argument);
    EXPECT_THROW(inspector().set(Inspector::splitPath("objects.probe.secret"), "3"), std::invalid_argument);
    EXPECT_EQ(probe.secret, 7);
}

TEST_F(TypeInspectorTest, ReachesTheConsoleCommands) {
    const Console::Result listed = plugin().getConsole().run("inspect objects.probe");
    EXPECT_TRUE(listed.ok) << listed.output;
    EXPECT_NE(listed.output.find("speed  number  2.5"), std::string::npos) << listed.output;

    const Console::Result set = plugin().getConsole().run("set objects.probe.speed 9");
    EXPECT_TRUE(set.ok) << set.output;
    EXPECT_DOUBLE_EQ(probe.getSpeed(), 9.0);
}

// An object leaves the inspector with its lifetime, so the inspector never reads an object that is gone.
TEST_F(TypeInspectorTest, ForgetsObjectsWhoseLifetimeEnded) {
    EXPECT_THROW(inspector().watch("probe", fixture.engine().getTypes().get<Probe>(), &probe, probe.lifetime.getLifetime()), std::invalid_argument);

    probe.lifetime.end();
    EXPECT_EQ(describe("objects"), "");
    EXPECT_TRUE(describe("").ends_with(" objects:objects:Empty:open")) << describe("");
    EXPECT_THROW(inspector().watch("probe", fixture.engine().getTypes().get<Probe>(), &probe, probe.lifetime.getLifetime()), std::invalid_argument);

    Probe other;
    plugin().watch("other", other, other.lifetime.getLifetime());
    EXPECT_EQ(describe("objects"), "other:TestProbe::open");
    plugin().unwatch("other");
    EXPECT_EQ(describe("objects"), "");
}

// The inspector window lists the open rows again four times per second, so listing the same object again allocates nothing.
TEST_F(TypeInspectorTest, ListsTheSameObjectAgainWithoutAllocating) {
    const std::vector<std::string> keys = Inspector::splitPath("objects.probe");
    inspector().list(keys, listing);

    const test::AllocationTracker tracker;
    inspector().list(keys, listing);
    EXPECT_EQ(tracker.getTotal(), 0U);
}

} // namespace haylen::debug
