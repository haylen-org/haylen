#include <gtest/gtest.h>

#include <exception>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "debug/ScriptInspector.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/Utf8.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/debug/Inspector.hpp"
#include "haylen/debug/TypeInspector.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/platform/Event.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::debug {

class ScriptInspectorTest : public ::testing::Test {
  protected:
    // A root of a plugin with one value, which takes the place of the root of the scripts with its name.
    class Tanks final : public haylen::debug::Inspector::Root {
      public:
        void summarize(std::string& value) override {
            value = "1 tank";
        }
        void list(std::span<const std::string> path, haylen::debug::Inspector::Listing& listing) override {
            listing.entries.assign(1, {.key = "level", .type = "number", .value = std::to_string(level), .editable = true, .expandable = false});
            EXPECT_TRUE(path.empty());
        }
        void set(std::span<const std::string> path, std::string_view text) override {
            EXPECT_EQ(path.size(), 1U);
            level = std::stoi(std::string(text));
        }

        int level = 3;
    };

    struct Gauge {
        static void describe(haylen::core::TypeBuilder<Gauge>& type) {
            type.name("TestGauge").field<&Gauge::level>("level", {.flags = {.inspect = true}, .unit = "liters", .group = "Tank", .hint = "How full the tank is."});
        }

        double level = 0.5;
        haylen::core::LifetimeSource lifetime;
    };

    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            debugging = require('haylen.debug')
            player = {speed = 220, name = 'Hero', alive = true, stats = {hp = 3}, items = {'axe', 'rope'}}
            camera = require('haylen.graphics2d').newCamera()
            debugging.watch('player', player)
            debugging.watch('camera', camera)
            function describe(path)
                local lines = {}
                for _, entry in ipairs(debugging.inspect(path)) do
                    lines[#lines + 1] = entry.key .. ':' .. entry.type .. ':' .. entry.value .. (entry.editable and ':edit' or '') .. (entry.expandable and ':open' or '')
                end
                return table.concat(lines, ' ')
            end
            function run(line)
                local ok, output = debugging.runCommand(line)
                return tostring(ok) .. ' ' .. output
            end
        )");
        // clang-format on
    }

    [[nodiscard]] double number(const std::string& expression) {
        return std::stod(fixture.lua("return " + expression));
    }

    test::LuaFixture fixture;
};

TEST_F(ScriptInspectorTest, ListsTheRootsTablesAndThePropertiesOfBoundObjects) {
    EXPECT_TRUE(fixture.lua("return describe()").starts_with("watched:table:2 values:open scenes:table:Empty:open autoloads:table:Empty:open globals:table:")) << fixture.lua("return describe()");
    EXPECT_NE(fixture.lua("return describe()").find(" selected:nil:nil frame:frame:"), std::string::npos) << fixture.lua("return describe()");
    EXPECT_TRUE(fixture.lua("return describe()").ends_with(" objects:objects:Empty:open")) << fixture.lua("return describe()");
    fixture.runLua("require('haylen.scene').push({name = 'play', score = 3})");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return describe('scenes')"), "1:table:play, 2 values:open");
    EXPECT_EQ(fixture.lua("return describe('watched.player')"), "alive:boolean:true:edit items:table:2 values:open name:string:Hero:edit speed:number:220:edit stats:table:1 value:open");
    EXPECT_EQ(fixture.lua("return describe('watched.player.items')"), "1:string:axe:edit 2:string:rope:edit");
    const std::string camera = fixture.lua("return describe('watched.camera')");
    EXPECT_NE(camera.find("minZoom:number:"), std::string::npos);
    EXPECT_NE(camera.find(":edit"), std::string::npos);
    EXPECT_NE(camera.find("viewSize:haylen.Vec2:"), std::string::npos) << camera;
    EXPECT_EQ(camera.find("viewSize:haylen.Vec2::edit"), std::string::npos);
    EXPECT_EQ(fixture.lua("return run('inspect watched.player.stats')"), "true hp  number  3");
}

// A description reaches the editor as JSON, so it keeps whole characters of a long text and replaces the bytes of a string that are not UTF-8.
TEST_F(ScriptInspectorTest, DescribesEveryTextAsWholeCharacters) {
    fixture.runLua("debugging.watch('texts', {long = string.rep('\\u{E9}', 100), broken = 'a\\xFFb', ['\\xFE'] = 1})");
    const std::vector<std::string> path = haylen::debug::Inspector::splitPath("watched.texts");
    haylen::debug::Inspector::Listing listing;
    lua::debug::ScriptInspector(fixture.engine().getService<lua::ScriptPlugin>().getState()).list(path, listing);
    const std::vector<haylen::debug::Inspector::Entry>& entries = listing.entries;
    ASSERT_EQ(entries.size(), 3U);

    for (const haylen::debug::Inspector::Entry& entry : entries) {
        EXPECT_TRUE(haylen::core::Utf8::isValid(entry.key)) << entry.key;
        EXPECT_TRUE(haylen::core::Utf8::isValid(entry.value)) << entry.value;
        EXPECT_NO_THROW(static_cast<void>(haylen::core::Json({{"key", entry.key}, {"value", entry.value}}).dump()));
    }
}

TEST_F(ScriptInspectorTest, EditsValuesThroughTheirSettersWithTheirChecks) {
    EXPECT_EQ(fixture.lua("return run('set watched.player.speed 300') .. ' ' .. player.speed .. ' ' .. math.type(player.speed)"), "true Set \"watched.player.speed\". 300 integer");
    EXPECT_EQ(fixture.lua("run('set watched.player.name Brave Hero') run('set watched.player.alive false') run('set watched.player.items.2 lamp') return player.name .. ' ' .. tostring(player.alive) .. ' ' .. player.items[2]"), "Brave Hero false lamp");
    EXPECT_EQ(fixture.lua("return run('set watched.player.speed fast')"), "false The value at \"watched.player.speed\" is a number, and \"fast\" is not one.");
    EXPECT_EQ(fixture.lua("return run('set watched.player.stats 1')"), "false The value at \"watched.player.stats\" is of the type \"table\", which the inspector does not edit. It edits numbers, booleans, strings, matrices and transforms of 3D.");
    EXPECT_EQ(fixture.lua("return run('set watched.camera.x 42') .. ' ' .. camera.x"), "true Set \"watched.camera.x\". 42.0");
    EXPECT_NE(fixture.lua("return run('set watched.camera.minZoom -1')").find("The smallest zoom must be above 0 and not above the largest zoom."), std::string::npos);
    EXPECT_NE(fixture.lua("return run('inspect nowhere')").find("The inspector has no root \"nowhere\"."), std::string::npos);
    EXPECT_NE(fixture.lua("return run('inspect watched.player.speed.deeper')").find("is of the type \"number\", which holds no \"deeper\"."), std::string::npos);
    EXPECT_EQ(fixture.lua("run('set watched.player.items.1x knife') return player.items[1]"), "axe") << "A key that only starts with digits is a name.";
}

// The root `objects` lists the native objects that C++ watches, so a script inspects them as the inspector window does.
TEST_F(ScriptInspectorTest, ListsTheNativeObjectsThatCppWatches) {
    Gauge gauge;
    fixture.engine().getTypes().add<Gauge>();
    fixture.engine().getService<haylen::debug::DebugPlugin>().watch("gauge", gauge, gauge.lifetime.getLifetime());
    EXPECT_EQ(fixture.lua("return describe('objects')"), "gauge:TestGauge::open");
    EXPECT_EQ(fixture.lua("return describe('objects.gauge')"), "level:number:0.5:edit");
    EXPECT_EQ(fixture.lua("local level = debugging.inspect('objects.gauge')[1] return level.group .. ' ' .. level.hint .. ' ' .. level.unit .. ' ' .. tostring(level.options)"), "Tank How full the tank is. liters nil");
    EXPECT_EQ(fixture.lua("return run('set objects.gauge.level 0.75')"), "true Set \"objects.gauge.level\".");
    EXPECT_DOUBLE_EQ(gauge.level, 0.75);
}

// A root that a plugin adds lists after the roots of the scripts and takes the place of the root of the scripts with its name until its owner ends.
TEST_F(ScriptInspectorTest, ListsTheRootsOfPluginsInThePlaceOfTheRootsOfTheScripts) {
    auto tanks = std::make_shared<Tanks>();
    haylen::core::LifetimeSource owner;
    haylen::debug::TypeInspector& inspector = fixture.engine().getService<haylen::debug::DebugPlugin>().getInspector();
    const haylen::core::Connection root = inspector.addRoot("globals", tanks, owner.getLifetime());
    EXPECT_TRUE(fixture.lua("return describe()").ends_with(" globals:globals:1 tank:open objects:objects:Empty:open")) << fixture.lua("return describe()");
    EXPECT_EQ(fixture.lua("return describe()").find("globals:table"), std::string::npos);
    EXPECT_EQ(fixture.lua("return describe('globals')"), "level:number:3:edit");
    EXPECT_EQ(fixture.lua("return run('set globals.level 7')"), "true Set \"globals.level\".");
    EXPECT_EQ(tanks->level, 7);
    EXPECT_THROW(static_cast<void>(inspector.addRoot("globals", tanks)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(inspector.addRoot("objects", tanks)), std::invalid_argument);

    owner.end();
    EXPECT_NE(fixture.lua("return describe()").find("globals:table:"), std::string::npos);
    EXPECT_FALSE(root.isConnected());
}

TEST_F(ScriptInspectorTest, HoldsWatchedValuesWeaklyAndStaysOffOutsideDevelopment) {
    fixture.runLua("debugging.watch('scratch', {1, 2, 3}) collectgarbage() collectgarbage()");
    EXPECT_EQ(fixture.lua("return describe('watched')").find("scratch"), std::string::npos);
    fixture.runLua("debugging.unwatch('camera')");
    EXPECT_EQ(fixture.lua("return describe('watched')"), "player:table:Hero, 5 values:open");
    EXPECT_NE(fixture.lua("debugging.setInspectorVisible(true)").find("The inspector is off outside development runs."), std::string::npos);
    EXPECT_FALSE(fixture.engine().getService<haylen::debug::DebugPlugin>().isInspectorVisible());
}

TEST(InspectorKeyTest, ShowsTheWindowInDevelopmentWithItsKey) {
    test::LuaFixture fixture({}, nullptr, {.development = true});
    haylen::debug::DebugPlugin& plugin = fixture.engine().getService<haylen::debug::DebugPlugin>();
    fixture.runLua("player = {speed = 1} require('haylen.debug').watch('player', player) require('haylen.debug').setInspectorVisible(true)");
    fixture.frames(3);
    EXPECT_TRUE(plugin.isInspectorVisible());
    EXPECT_EQ(fixture.lua("local ok, output = require('haylen.debug').runCommand('inspector false') return output"), "The inspector is hidden.");

    haylen::platform::Event key;
    key.type = haylen::platform::Event::Type::KeyDown;
    key.key = haylen::input::Key::F2;
    fixture.engine().handleEvent(key);
    fixture.frames(1);
    EXPECT_TRUE(plugin.isInspectorVisible());
    fixture.runLua("require('haylen.debug').setInspectorKey('f6')");
    fixture.engine().handleEvent(key);
    fixture.frames(1);
    EXPECT_TRUE(plugin.isInspectorVisible());
    EXPECT_EQ(fixture.lua("return require('haylen.debug').inspectorKey()"), "f6");
}

// The inspector edits a transform of 3D and a matrix as their numbers apart by commas, and refuses a text that holds another count of numbers.
TEST_F(ScriptInspectorTest, EditsTransformsAndMatricesAsTheirNumbers) {
    // clang-format off
    fixture.runLua(R"(
        local graphics3d, m = require('haylen.graphics3d'), require('haylen.math')
        nodesWorld = require('haylen.nodes').newWorld()
        local triangle = graphics3d.newMesh({positions = {m.vec3(-1, -1, 0), m.vec3(1, -1, 0), m.vec3(0, 1, 0)}, indices = {1, 2, 3}})
        node = require('haylen.nodes3d').tree(nodesWorld):add({})
        instance = graphics3d.renderWorld(nodesWorld):add({mesh = triangle, materials = {graphics3d.newMaterial({})}})
        debugging.watch('node', node)
        debugging.watch('instance', instance)
    )");
    // clang-format on
    haylen::debug::TypeInspector& inspector = fixture.engine().getService<haylen::debug::DebugPlugin>().getInspector();
    inspector.set(haylen::debug::Inspector::splitPath("watched.node.transform"), "1, 2, 3, 0, 0, 0, 1, 2, 2, 2");
    EXPECT_NEAR(number("node.y"), 2.0, 0.001);
    EXPECT_NEAR(number("node.scale.z"), 2.0, 0.001);

    inspector.set(haylen::debug::Inspector::splitPath("watched.instance.transform"), "1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 4, 5, 6, 1");
    EXPECT_NEAR(number("instance.transform:column(4).y"), 5.0, 0.001);

    std::string refused;
    try {
        inspector.set(haylen::debug::Inspector::splitPath("watched.node.transform"), "1, 2, 3");
    } catch (const std::exception& error) {
        refused = error.what();
    }

    EXPECT_NE(refused.find("The value at \"watched.node.transform\" takes 10 numbers apart by commas"), std::string::npos);
    EXPECT_NEAR(number("node.x"), 1.0, 0.001);
}

} // namespace haylen::lua::debug
