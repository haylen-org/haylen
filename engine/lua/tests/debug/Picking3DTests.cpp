#include <gtest/gtest.h>

#include <exception>
#include <string>

#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/debug/Inspector.hpp"
#include "haylen/debug/TypeInspector.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/GamepadButton.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/platform/Event.hpp"
#include "support/LuaUiFixture.hpp"

namespace haylen::lua::debug {

// Runs an app in development whose scene draws a render world through a camera that looks at its origin from 6 meters, with a pickable triangle that a mesh instance and the mesh of a node show, the inspector open and the pick on the screen on, and presses and drags on the screen with a finger and drives it with the keys and the gamepad.
class Picking3DTest : public ::testing::Test, public test::LuaUiFixture {
  protected:
    Picking3DTest() : test::LuaUiFixture({{"haylen.json", R"({"name": "Picking 3D", "identifier": "com.haylen.app.picking3d"})"}}, {.development = true}) {}

    void SetUp() override {
        // clang-format off
        getFixture().runLua(R"(
            debug = require('haylen.debug')
            graphics3d = require('haylen.graphics3d')
            nodes3d = require('haylen.nodes3d')
            m = require('haylen.math')
            nodesWorld = require('haylen.nodes').newWorld()
            world = graphics3d.renderWorld(nodesWorld)
            camera = graphics3d.newCamera()
            camera.position = m.vec3(0, 0, 6)
            material = graphics3d.newMaterial({})
            triangle = graphics3d.newMesh({positions = {m.vec3(-1, -1, 0), m.vec3(1, -1, 0), m.vec3(0, 1, 0)}, indices = {1, 2, 3}, pickable = true})
            tree = nodes3d.tree(nodesWorld)
            require('haylen.scene').push({
                update = function(self, dt) tree:update() end,
                render = function(self) graphics3d.render(world, camera) end,
            })
            debug.setInspectorVisible(true)
            debug.setPicking(true)
        )");
        // clang-format on
        ASSERT_TRUE(getFixture().readShaders3D());
        frames(2);
    }

    // The middle of the visible area, which the fingers of the fixture take, where the camera shows the origin of the world.
    [[nodiscard]] haylen::math::Vec2 middle() {
        return getEngine().getService<haylen::graphics::Viewport>().getVisibleRect().getSize() * 0.5F;
    }

    void tap(haylen::math::Vec2 point) {
        touch(haylen::platform::Event::Type::TouchBegan, 1, point);
        frames();
        touch(haylen::platform::Event::Type::TouchEnded, 1, point);
        frames(2);
    }

    void slide(haylen::math::Vec2 from, haylen::math::Vec2 to) {
        touch(haylen::platform::Event::Type::TouchBegan, 1, from);
        frames();
        for (int step = 1; step <= 8; ++step) {
            touch(haylen::platform::Event::Type::TouchMoved, 1, from + (to - from) * (static_cast<float>(step) / 8.0F));
            frames();
        }

        touch(haylen::platform::Event::Type::TouchEnded, 1, to);
        frames(2);
    }

    [[nodiscard]] double number(const std::string& expression) {
        return std::stod(getFixture().lua("return " + expression));
    }
};

// A tap selects the mesh instance under it, and the dot at its position moves it in the plane of the screen, which the matrix of its transform takes.
TEST_F(Picking3DTest, SelectsAMeshInstanceAndMovesItWithTheFinger) {
    getFixture().runLua("instance = world:add({mesh = triangle, materials = {material}})");
    frames();
    tap(middle());
    ASSERT_EQ(getFixture().lua("return tostring(debug.selected() == instance)"), "true");

    slide(middle(), middle() + haylen::math::Vec2{40.0F, 0.0F});
    EXPECT_GT(number("instance.transform:column(4).x"), 0.1);
    EXPECT_NEAR(number("instance.transform:column(4).y"), 0.0, 0.01);
    EXPECT_NEAR(number("instance.transform:column(4).z"), 0.0, 0.01);
}

// A tap on the mesh of a node selects the node, whose transform lives in the space of its parent, so the parent that scales by 2 halves what the finger moves it.
TEST_F(Picking3DTest, SelectsANodeAndMovesItInTheSpaceOfItsParent) {
    // clang-format off
    getFixture().runLua(R"(
        parent = tree:add({scale = m.vec3(2, 2, 2)})
        child = parent:add({})
        graphics3d.setMesh(child:addComponent('mesh3d'), triangle, {material})
    )");
    // clang-format on
    frames(2);
    tap(middle());
    ASSERT_EQ(getFixture().lua("return tostring(debug.selected() == child)"), "true");

    slide(middle(), middle() + haylen::math::Vec2{40.0F, 0.0F});
    const double moved = number("child.worldPosition.x");
    EXPECT_GT(moved, 0.1);
    EXPECT_NEAR(number("child.x"), moved / 2.0, 0.01);
    EXPECT_NEAR(number("child.y"), 0.0, 0.01);
    EXPECT_NEAR(number("parent.x"), 0.0, 0.01);
}

// A script that keeps where its cars stand tells the gizmo the place on the lane, which is twice as large as the world, and hears the new place, while the gizmo leaves the instance that the script drives alone.
TEST_F(Picking3DTest, MovesWhatASourceOfAScriptPlacesThroughTheSource) {
    // clang-format off
    getFixture().runLua(R"(
        car = world:add({mesh = triangle, materials = {material}})
        place = m.vec3(1, 0, 0)
        lane = m.compose({-2, 0, 0}, nil, {2, 2, 2})
        connection = graphics3d.addPickSource('traffic', {
            place = function(instance) return instance == car and {transform = m.compose(place), parent = lane} or nil end,
            move = function(instance, transform) place = transform:column(4):xyz() end,
        })
    )");
    // clang-format on
    frames();
    tap(middle());
    ASSERT_EQ(getFixture().lua("return tostring(debug.selected() == car)"), "true");

    slide(middle(), middle() + haylen::math::Vec2{40.0F, 0.0F});
    EXPECT_GT(number("place.x"), 1.05);
    EXPECT_NEAR(number("place.y"), 0.0, 0.01);
    EXPECT_EQ(number("car.transform:column(4).x"), 0.0);

    getFixture().runLua("connection:disconnect()");
    frames();
    slide(middle(), middle() + haylen::math::Vec2{40.0F, 0.0F});
    EXPECT_GT(number("car.transform:column(4).x"), 0.1);
}

// A source without a function that moves gives the gizmo nothing to drag, so an edit never stands for one frame alone.
TEST_F(Picking3DTest, LeavesWhatASourceOnlyPlacesWhereItIs) {
    // clang-format off
    getFixture().runLua(R"(
        car = world:add({mesh = triangle, materials = {material}})
        graphics3d.addPickSource('traffic', {place = function(instance) return {transform = instance.transform} end})
    )");
    // clang-format on
    frames();
    tap(middle());
    slide(middle(), middle() + haylen::math::Vec2{40.0F, 0.0F});
    EXPECT_EQ(getFixture().lua("return tostring(debug.selected() == car)"), "true");
    EXPECT_EQ(number("car.transform:column(4).x"), 0.0);
}

// The nearest instance under the press wins, and a press where no instance draws clears the selection.
TEST_F(Picking3DTest, PicksTheNearestInstanceAndClearsOnEmptySpace) {
    // clang-format off
    getFixture().runLua(R"(
        far = world:add({mesh = triangle, materials = {material}, transform = m.compose({0, 0, -2})})
        near = world:add({mesh = triangle, materials = {material}, transform = m.compose({0, 0, 2})})
    )");
    // clang-format on
    frames();
    tap(middle());
    EXPECT_EQ(getFixture().lua("return tostring(debug.selected() == near)"), "true");

    tap({4.0F, 4.0F});
    EXPECT_EQ(getFixture().lua("return tostring(debug.selected())"), "nil");
}

// A press on empty space gives the screen the focus, accept picks under the aim at the middle, the west button picks a handle of the gizmo and the stick steers it, and accept goes back to the aim.
TEST_F(Picking3DTest, PicksAndSteersWithTheKeysAndTheGamepad) {
    getFixture().runLua("instance = world:add({mesh = triangle, materials = {material}})");
    frames();
    tap({4.0F, 4.0F});
    ASSERT_EQ(getFixture().lua("return tostring(debug.selected())"), "nil");

    key(haylen::input::Key::Enter);
    frames();
    ASSERT_EQ(getFixture().lua("return tostring(debug.selected() == instance)"), "true");

    button(haylen::input::GamepadButton::West);
    stick({0.0F, -1.0F});
    frames(10);
    stick({0.0F, 0.0F});
    frames(2);
    const double raised = number("instance.transform:column(4).y");
    EXPECT_GT(raised, 0.1);
    EXPECT_NEAR(number("instance.transform:column(4).x"), 0.0, 0.01);

    button(haylen::input::GamepadButton::South);
    stick({0.0F, -1.0F});
    frames(4);
    stick({0.0F, 0.0F});
    frames(2);
    EXPECT_NEAR(number("instance.transform:column(4).y"), raised, 0.001);
}

// The inspector edits a transform of 3D and a matrix as their numbers apart by commas, and refuses a text that holds another count of numbers.
TEST_F(Picking3DTest, EditsTransformsAndMatricesAsTheirNumbers) {
    // clang-format off
    getFixture().runLua(R"(
        node = tree:add({})
        instance = world:add({mesh = triangle, materials = {material}})
        debug.watch('node', node)
        debug.watch('instance', instance)
    )");
    // clang-format on
    haylen::debug::TypeInspector& inspector = getEngine().getService<haylen::debug::DebugPlugin>().getInspector();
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
