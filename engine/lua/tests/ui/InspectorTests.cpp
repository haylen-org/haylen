#include <gtest/gtest.h>

#include <cstddef>
#include <string>

#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "support/LuaUiFixture.hpp"

namespace haylen::lua::ui {

class InspectorTest : public ::testing::Test, public test::LuaUiFixture {
  protected:
    // Returns the center of the node of the GUI that the Lua global names, from the design coordinates that `bounds` returns.
    [[nodiscard]] haylen::math::Vec2 getCenter(const std::string& gui, const std::string& id) {
        const std::string center = getFixture().lua("local b = " + gui + ":bounds('" + id + "') return b.x + b.width / 2 .. ',' .. b.y + b.height / 2");
        const std::size_t comma = center.find(',');
        if (comma == std::string::npos) {
            ADD_FAILURE() << center;
            return {};
        }

        return haylen::math::Vec2{std::stof(center.substr(0, comma)), std::stof(center.substr(comma + 1))} - getEngine().getService<haylen::graphics::Viewport>().getVisibleRect().getMin();
    }

    void hover(const std::string& gui, const std::string& id) {
        pointer(haylen::platform::Event::Type::MouseMove, getCenter(gui, id));
        frames(2);
    }

    void click(const std::string& gui, const std::string& id) {
        const haylen::math::Vec2 point = getCenter(gui, id);
        pointer(haylen::platform::Event::Type::MouseMove, point);
        frames(1);
        pointer(haylen::platform::Event::Type::MouseDown, point);
        frames(1);
        pointer(haylen::platform::Event::Type::MouseUp, point);
        frames(2);
    }
};

TEST_F(InspectorTest, InspectsTheTreeAndTheStyleOfAGui) {
    // clang-format off
    getFixture().runLua(R"(
        ui = require('haylen.ui')
        hud = ui.mount(ui.column{id = 'panel', padding = 20,
            ui.button{id = 'play', text = 'Play', style = {hovered = {background = '#FF00C800'}}},
        }, {placement = 'screen'})
    )");
    // clang-format on
    frames(2);
    EXPECT_EQ(getFixture().lua("local nodes = hud:inspect() return nodes[1].kind .. ' ' .. nodes[1].id .. ' ' .. nodes[1].depth .. ' ' .. nodes[1].padding.left .. ' ' .. nodes[2].id .. ' ' .. nodes[2].depth"), "column panel 0 20.0 play 1");
    EXPECT_EQ(getFixture().lua("local play = hud:inspect()[2] return tostring(play.bounds.width == hud:bounds('play').width) .. ' ' .. tostring(play.measured.width > 0) .. ' ' .. type(play.constraints.width.mode) .. ' ' .. tostring(play.visible)"), "true true string true");

    hover("hud", "play");
    EXPECT_EQ(getFixture().lua("return tostring(hud:inspect()[2].states.hovered)"), "true");
    // clang-format off
    EXPECT_EQ(getFixture().lua(R"(
        local style = hud:inspectStyle('play')
        for _, value in ipairs(style.values) do
            if value.key == 'background' and value.layer == 'node' then
                return value.block .. ' ' .. tostring(value.applied) .. ' ' .. tostring(style.key:find('hovered') ~= nil)
            end
        end
    )"), "hovered true true");
    // clang-format on
    EXPECT_NE(getFixture().lua("hud:inspectStyle('nothing')").find("The GUI has no node with the id \"nothing\"."), std::string::npos);
}

TEST_F(InspectorTest, ShowsTheFocusTheEventsAndTheCountersOfTheFrame) {
    // clang-format off
    getFixture().runLua(R"(
        ui = require('haylen.ui')
        ui.setInspecting(true)
        ui.setLayoutBoundsVisible(true)
        bar = ui.mount(ui.row{id = 'bar',
            ui.button{id = 'a', text = 'Alpha', autofocus = true},
            ui.button{id = 'b', text = 'Beta'},
        }, {placement = 'screen'})
    )");
    // clang-format on
    frames(2);
    EXPECT_EQ(getFixture().lua("return tostring(ui.inspecting()) .. ' ' .. tostring(ui.layoutBoundsVisible())"), "true true");
    EXPECT_EQ(getFixture().lua("local path = ui.focusPath() return tostring(path.gui == bar) .. ' ' .. path.nodes[1].id .. ' ' .. path.nodes[#path.nodes].id"), "true bar a");
    // clang-format off
    EXPECT_EQ(getFixture().lua(R"(
        local found = {}
        for _, target in ipairs(ui.focusTargets()) do
            if target.gui == bar then
                found[#found + 1] = target.id .. '=' .. tostring(target.focused)
            end
        end
        return table.concat(found, ' ')
    )"), "a=true b=false");
    // clang-format on

    click("bar", "b");
    EXPECT_EQ(getFixture().lua("local log = ui.eventLog() local event = log[#log] return event.kind .. ' ' .. event.id .. ' ' .. event.name .. ' ' .. math.type(event.frame)"), "button b click integer");
    EXPECT_EQ(getFixture().lua("ui.clearEventLog() return #ui.eventLog()"), "0");
    EXPECT_EQ(getFixture().lua("local c = ui.counters() return math.type(c.layout.measures) .. ' ' .. math.type(c.layout.roots.change) .. ' ' .. math.type(c.style.resolves) .. ' ' .. math.type(c.paint.kept)"), "integer integer integer integer");

    getFixture().runLua("ui.setInspecting(false) ui.setLayoutBoundsVisible(false)");
    click("bar", "a");
    EXPECT_EQ(getFixture().lua("return #ui.eventLog() .. ' ' .. tostring(ui.focusPath() ~= nil)"), "0 true");
}

// The GUIs of a surface show in the inspector as those of the screen do, with the surface that they are on.
TEST_F(InspectorTest, ShowsTheGuisOfASurface) {
    // clang-format off
    getFixture().runLua(R"(
        ui = require('haylen.ui')
        surface = ui.newSurface({width = 200, height = 100, name = 'door panel'})
        panel = ui.mount(ui.column{ui.button{id = 'open', text = 'Open', width = 80, height = 40}}, {surface = surface, placement = 'screen'})
        ui.setInspecting(true)
    )");
    // clang-format on
    frames(3);
    EXPECT_EQ(getFixture().lua("return tostring(panel:inspect()[2].clip ~= nil) .. ' ' .. tostring(ui.counters().paint.records + ui.counters().paint.kept > 0)"), "true true");
    // clang-format off
    EXPECT_EQ(getFixture().lua(R"(
        for _, target in ipairs(ui.focusTargets()) do
            if target.gui == panel then
                return target.id .. ' ' .. target.surface.name .. ' ' .. target.bounds.width
            end
        end
    )"), "open door panel 80.0");
    // clang-format on

    getFixture().runLua("surface:pointer('down', 20, 20) surface:pointer('up', 20, 20)");
    frames(2);
    EXPECT_EQ(getFixture().lua("local log = ui.eventLog() return #log > 0 and log[#log].id"), "open");
    EXPECT_NE(getFixture().lua("return select(2, require('haylen.debug').runCommand('guiTree'))").find("on the surface \"door panel\""), std::string::npos);
}

} // namespace haylen::lua::ui
