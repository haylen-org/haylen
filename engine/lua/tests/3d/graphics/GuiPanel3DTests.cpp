#include <gtest/gtest.h>

#include <string>

#include "haylen/core/Engine.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// Mounts GUIs on panels of a render world from Lua, points at them with rays and shows captions, on the headless engine.
class GuiPanel3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.runLua(R"(
            m = require('haylen.math')
            ui = require('haylen.ui')
            graphics3d = require('haylen.graphics3d')
            nodesWorld = require('haylen.nodes').newWorld()
            world = graphics3d.renderWorld(nodesWorld)
            camera = graphics3d.newCamera({position = m.vec3(0, 0, 2)})
            clicks = {}
            require('haylen.scene').push({render = function() graphics3d.render(world, camera) end})
            function mount(panel)
                return ui.mount(ui.column{
                    ui.button{id = 'open', text = 'Open', width = 160, height = 60, onClick = function(event) clicks[#clicks + 1] = event.id end},
                }, {surface = panel.surface})
            end
            function aim(panel, x, y)
                local point = panel:worldPoint(m.vec2(x, y))
                return m.ray3d(camera.position, point - camera.position)
            end
            function f(...)
                local texts = {}
                for index, value in ipairs({...}) do
                    texts[index] = string.format('%.2f', value + 0)
                end
                return table.concat(texts, ' ')
            end
        )");
        // clang-format on
        ASSERT_TRUE(fixture.readShaders3D());
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

// A panel keeps its options as properties, lays its GUIs out on its surface and presses them by the rays of the script, which hears whether the panel took each one.
TEST_F(GuiPanel3DTest, ShowsAGuiThatRaysPress) {
    fixture.runLua("panel = world:addGuiPanel({size = m.vec2(0.8, 0.4), curveRadius = 1.5}) gui = mount(panel)");
    fixture.frames(3);
    EXPECT_EQ(lua("return f(panel.size.x, panel.size.y, panel.unitsPerMeter, panel.curveRadius, panel.resolution) .. ' ' .. panel.maxSide .. ' ' .. tostring(panel.interactive) .. ' ' .. tostring(panel.valid) .. ' ' .. tostring(panel.layer)"), "0.80 0.40 400.00 1.50 0.00 2048 true true false");

    // The shorter side of the surface rounds to whole pixels, so its units may differ from those of the panel by less than one.
    EXPECT_EQ(lua("local area = panel.surface.safeArea return string.format('%.0f %.0f', area.width, area.height) .. ' ' .. tostring(gui.mounted) .. ' ' .. tostring(panel.surface.visible)"), "320 160 true true");
    EXPECT_EQ(lua("local point = panel:findPoint(aim(panel, 80, 30)) return f(point.x, point.y)"), "80.00 30.00");
    EXPECT_EQ(lua("return tostring(panel:findPoint(m.ray3d(m.vec3(5, 0, 2), m.vec3(0, 0, -1)))) .. ' ' .. tostring(panel:screenPoint(m.vec2(160, 80)) ~= nil)"), "nil true");

    EXPECT_EQ(lua("return tostring(world:point(aim(panel, 80, 30), 'down'))"), "true");
    fixture.frames(1);
    EXPECT_EQ(lua("return tostring(world:point(aim(panel, 80, 30), 'up'))"), "true");
    fixture.frames(2);
    EXPECT_EQ(lua("return table.concat(clicks, ' ') .. ' ' .. tostring(panel.surface.focused)"), "open true");
    EXPECT_EQ(lua("return tostring(world:point(aim(panel, 300, 150), 'down')) .. ' ' .. tostring(world:point(aim(panel, 80, 30), 'down', {layers = 0}))"), "false false");
    EXPECT_NE(lua("world:point(aim(panel, 80, 30), 'press')").find("unknown value 'press'"), std::string::npos);
    EXPECT_NE(lua("world:point(aim(panel, 80, 30), 'down', {finger = 1})").find("Unknown option \"finger\"."), std::string::npos);

    fixture.runLua("panel.curveRadius = 0 panel.transform = m.compose({1, 0, 0}) panel.color = {r = 1, g = 1, b = 1, a = 0.5} panel.visible = false");
    EXPECT_EQ(lua("local corner = panel:worldPoint(m.vec2(0, 0)) return f(corner.x, corner.y, corner.z, panel.color.a)"), "0.60 0.20 0.00 0.50");
    EXPECT_EQ(lua("world:remove(panel) return tostring(panel.valid) .. ' ' .. tostring(world:contains(panel))"), "false false");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A script asks in its update where the last frame showed a point of the panel, and hears nothing once the view of that frame left the panel out.
TEST_F(GuiPanel3DTest, TellsTheUpdateOfAScriptWhereItShows) {
    fixture.runLua("panel = world:addGuiPanel() gui = mount(panel) require('haylen.scene').push({update = function() shown = panel:screenPoint(m.vec2(0, 0)) end, render = function() graphics3d.render(world, camera) end})");
    fixture.frames(3);
    EXPECT_EQ(lua("return tostring(shown ~= nil)"), "true");

    fixture.runLua("camera.position = m.vec3(0, 0, -2)");
    fixture.frames(2);
    EXPECT_EQ(lua("return tostring(shown)"), "nil");
}

// The surface of a panel ends with its owner, and a panel refuses what makes no image and another world.
TEST_F(GuiPanel3DTest, EndsWithItsOwnerAndRefusesWrongPanels) {
    fixture.runLua("owner = {} panel = world:addGuiPanel({owner = owner}) gui = mount(panel) owner = nil collectgarbage()");
    fixture.frames(2);
    EXPECT_EQ(lua("return tostring(panel.surface.closed) .. ' ' .. tostring(gui.mounted)"), "true false");

    EXPECT_NE(lua("world:addGuiPanel({size = m.vec2(0, 1)})").find("panel"), std::string::npos);
    EXPECT_NE(lua("world:addGuiPanel({curve = 2})").find("Unknown option \"curve\"."), std::string::npos);
    EXPECT_NE(lua("graphics3d.renderWorld(require('haylen.nodes').newWorld()):remove(world:addGuiPanel())").find("This part belongs to another render world. Remove it from the world that you added it to."), std::string::npos);
}

// The component of a node of 3D shows its GUI where the node stands, and a scene names its properties.
TEST_F(GuiPanel3DTest, StandsOnANode) {
    // clang-format off
    fixture.runLua(R"(
        node = require('haylen.nodes3d').tree(nodesWorld):add({name = 'Terminal', position = m.vec3(0, 1, 0)})
        component = node:addComponent('guiPanel3d', {size = m.vec2(0.8, 0.4)})
        panel = graphics3d.guiPanel(component)
        gui = mount(panel)
    )");
    // clang-format on
    fixture.frames(3);
    EXPECT_EQ(lua("local center = panel:worldPoint(m.vec2(160, 80)) return f(center.x, center.y, center.z) .. ' ' .. tostring(gui.mounted)"), "0.00 1.00 0.00 true");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// Captions show with the name of who speaks, leave by their number or their time and stand before the head or on a point of the world.
TEST_F(GuiPanel3DTest, ShowsCaptions) {
    fixture.runLua("captions = world:addCaptions() first = captions:show('Hello there.', {speaker = 'Mara', duration = 0}) second = captions:show('Bye!', {duration = 0.2})");
    EXPECT_EQ(lua("return captions.count .. ' ' .. captions.placement .. ' ' .. tostring(second > first) .. ' ' .. f(captions.distance, captions.width) .. ' ' .. tostring(captions.valid)"), "2 head true 2.00 0.75 true");
    fixture.frames(20);
    EXPECT_EQ(lua("return captions.count .. ' ' .. tostring(captions:remove(first)) .. ' ' .. tostring(captions:remove(first)) .. ' ' .. captions.count"), "1 true false 0");

    fixture.runLua("captions.placement = 'world' captions.point = m.vec3(0, 1, 0) captions:show('Over here!')");
    fixture.frames(2);
    EXPECT_EQ(lua("captions:clear() return captions.count .. ' ' .. captions.placement .. ' ' .. f(captions.point.y)"), "0 world 1.00");
    EXPECT_NE(lua("captions:show('')").find("A caption needs a text."), std::string::npos);
    EXPECT_NE(lua("captions:show('Hi', {time = 2})").find("Unknown option \"time\"."), std::string::npos);
    EXPECT_NE(lua("captions.width = 9").find("The width of the captions of a world must be an angle from 0.1 to 2 radians."), std::string::npos);
    EXPECT_EQ(lua("world:remove(captions) return tostring(captions.valid)"), "false");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::lua::graphics3d
