#include <gtest/gtest.h>

#include <algorithm>
#include <string>

#include "gpu/NullDevice.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/platform/Accessibility.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/platform/Event.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::ui {

// The surfaces of `haylen.ui`: GUIs that a script mounts on a render target lay out in its area, take the pointers that the script hands them and keep a focus of their own.
class SurfaceTest : public ::testing::Test {
  protected:
    void key(haylen::input::Key code) {
        for (const haylen::platform::Event::Type type : {haylen::platform::Event::Type::KeyDown, haylen::platform::Event::Type::KeyUp}) {
            haylen::platform::Event event;
            event.type = type;
            event.key = code;
            fixture.engine().handleEvent(event);
            fixture.frames(1);
        }
    }

    test::LuaFixture fixture;
};

TEST_F(SurfaceTest, MountsAGuiOnASurfaceAndPressesItThroughThePointerOfTheScript) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        clicks = {}
        surface = ui.newSurface({width = 400, height = 200, pixelDensity = 2, safeInsets = {left = 10, top = 20, right = 0, bottom = 0}, clearColor = '#FF203040'})
        panel = ui.mount(ui.column{
            ui.button{id = 'open', text = 'Open', onClick = function(event) clicks[#clicks + 1] = event.id end},
        }, {surface = surface})
    )");
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return surface.width .. ' ' .. surface.height .. ' ' .. surface.pixelDensity .. ' ' .. tostring(surface.safeArea)"), "400 200 2.0 Rect2D(10.0, 20.0, 190.0, 80.0)");
    EXPECT_EQ(fixture.lua("return tostring(surface.target ~= nil) .. ' ' .. tostring(surface.output) .. ' ' .. tostring(surface.closed) .. ' ' .. tostring(panel.mounted)"), "true nil false true");
    EXPECT_EQ(fixture.lua("local b = panel:bounds('open') return b.x .. ' ' .. b.y"), "10.0 20.0");

    fixture.runLua("local b = panel:bounds('open') local x, y = b.x + b.width / 2, b.y + b.height / 2 surface:pointer('down', x, y) at = {x, y}");
    fixture.frames(1);
    fixture.runLua("surface:pointer('up', at[1], at[2])");
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return table.concat(clicks, ' ') .. ' ' .. panel:hitTest(at[1], at[2]).id"), "open open");

    // A surface whose shape changes keeps its GUIs, and a closed surface lets them go in the next update.
    fixture.runLua("surface:reshape({width = 600}) surface.clearColor = '#00000000'");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return surface.width .. ' ' .. surface.height .. ' ' .. tostring(panel.mounted)"), "600 200 true");
    fixture.runLua("surface:close()");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(surface.closed) .. ' ' .. tostring(panel.mounted)"), "true false");
}

// A surface of two pixels a unit tells every place in its units, where the screen would tell design units.
TEST_F(SurfaceTest, TellsThePlacesOfItsNodesInItsUnits) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        surface = ui.newSurface({width = 400, height = 300, pixelDensity = 2})
        panel = ui.mount(ui.column{
            ui.button{id = 'open', text = 'Open', height = 40, onPress = function(event) pressed = event end},
            ui.collection{id = 'rows', height = 80, types = {row = {template = ui.label{text = 'Row', height = 30}}}},
        }, {surface = surface, placement = 'screen'})
        panel:collection('rows'):setItems({{id = 'first', type = 'row'}})
    )");
    // clang-format on
    fixture.frames(3);
    fixture.runLua("surface:pointer('down', 30, 25)");
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return pressed.x .. ' ' .. pressed.y"), "30.0 25.0");
    EXPECT_EQ(fixture.lua("local cell = panel:collection('rows'):cellOf('first'):bounds() local rows = panel:bounds('rows') return tostring(cell.y == rows.y) .. ' ' .. cell.width"), "true 200.0");
    EXPECT_EQ(fixture.lua("return tostring(panel:inspect()[2].bounds == panel:bounds('open'))"), "true");
}

// The first direction of the player shows the ring of the focus where it is, and the next one moves it.
TEST_F(SurfaceTest, HandsTheKeysToTheSurfaceThatHoldsThem) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        screen = ui.mount(ui.column{ui.button{id = 'first', text = 'First', autofocus = true}, ui.button{id = 'second', text = 'Second'}})
        surface = ui.newSurface({width = 300, height = 200})
        panel = ui.mount(ui.column{ui.button{id = 'one', text = 'One', autofocus = true}, ui.button{id = 'two', text = 'Two'}}, {surface = surface})
        surface.focused = true
    )");
    // clang-format on
    fixture.frames(2);
    key(haylen::input::Key::Down);
    key(haylen::input::Key::Down);
    EXPECT_EQ(fixture.lua("return tostring(panel:states('two').focused) .. ' ' .. tostring(screen:states('first').focused) .. ' ' .. tostring(surface.focused)"), "true true true");
    EXPECT_EQ(fixture.lua("return tostring(ui.focused().gui == panel) .. ' ' .. ui.focused().id .. ' ' .. ui.focusPath().nodes[2].id"), "true two two");

    fixture.runLua("surface.focused = false");
    key(haylen::input::Key::Down);
    key(haylen::input::Key::Down);
    EXPECT_EQ(fixture.lua("return tostring(screen:states('second').focused) .. ' ' .. tostring(panel:states('two').focused) .. ' ' .. tostring(surface.focused)"), "true true false");
    EXPECT_EQ(fixture.lua("return tostring(ui.focused().gui == screen)"), "true");
}

TEST_F(SurfaceTest, KeepsWhereTheTargetShowsOnTheScreenAndWhetherItDecorates) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        m = require('haylen.math')
        surface = ui.newSurface({width = 400, height = 200, decorative = true})
        before = tostring(surface.screenCorners)
        surface.screenCorners = {m.vec2(10, 20), m.vec2(410, 20), {x = 410, y = 220}, m.vec2(10, 220)}
        corners = surface.screenCorners
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return tostring(surface.decorative) .. ' ' .. before"), "true nil");
    EXPECT_EQ(fixture.lua("return #corners .. ' ' .. corners[1].x .. ' ' .. corners[3].y .. ' ' .. corners[4].x"), "4 10.0 220.0 10.0");
    fixture.runLua("surface.decorative = false surface.screenCorners = nil");
    EXPECT_EQ(fixture.lua("return tostring(surface.decorative) .. ' ' .. tostring(surface.screenCorners)"), "false nil");
    EXPECT_NE(fixture.lua("return select(2, pcall(function() surface.screenCorners = {m.vec2(0, 0)} end))").find("The \"screenCorners\" of a surface are four points, the corners of its target on the screen from the top left one clockwise, or nil."), std::string::npos);
    EXPECT_NE(fixture.lua("return select(2, pcall(function() surface.screenCorners = {m.vec2(0 / 0, 0), m.vec2(0, 0), m.vec2(0, 0), m.vec2(0, 0)} end))").find("The corners of a surface of the UI on the screen must be finite."), std::string::npos);
}

// The pointer of the script answers at once whether the GUIs take it, and a surface that nobody sees or that waits for a target of the script keeps its GUIs.
TEST_F(SurfaceTest, TellsWhichPointersItTakesAndDrawsWhereTheScriptSays) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        m = require('haylen.math')
        graphics = require('haylen.graphics')
        surface = ui.newSurface({width = 300, height = 200, mipmaps = true})
        panel = ui.mount(ui.column{ui.button{id = 'open', text = 'Open', width = 100, height = 50}}, {surface = surface})
    )");
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return tostring(surface:pointer('down', 50, 25)) .. ' ' .. tostring(surface:pointer('up', 50, 25)) .. ' ' .. tostring(surface:pointer('down', 290, 190))"), "true true false");
    EXPECT_EQ(fixture.lua("return tostring(surface.mipmaps) .. ' ' .. tostring(surface.visible) .. ' ' .. surface.target.texture.mipLevels"), "true true 9");
    EXPECT_EQ(fixture.device().getGpu().getLastFrame().mipmapGenerations, 1);

    fixture.runLua("surface.visible = false");
    fixture.frames(1);
    EXPECT_EQ(fixture.device().getGpu().getLastFrame().mipmapGenerations, 0);
    EXPECT_EQ(fixture.lua("return tostring(surface.visible) .. ' ' .. tostring(panel.mounted)"), "false true");

    fixture.runLua("surface.visible = true own = surface.target image = graphics.newRenderTarget(300, 200) surface:setSharedTarget(image)");
    EXPECT_EQ(fixture.lua("return tostring(surface.target.texture == image.texture)"), "true");
    fixture.runLua("surface:setSharedTarget(nil)");
    EXPECT_EQ(fixture.lua("return tostring(surface.target.texture == own.texture)"), "true");
    EXPECT_NE(fixture.lua("surface:setSharedTarget(graphics.newRenderTarget(10, 10))").find("error: "), std::string::npos);
    EXPECT_NE(fixture.lua("surface:close() return surface:pointer('down', 1, 1)").find("error: "), std::string::npos);
}

// A function of the script places the elements of screen readers on the screen until its owner ends.
TEST_F(SurfaceTest, PlacesItsElementsWithTheMapOfTheScript) {
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        m = require('haylen.math')
        surface = ui.newSurface({width = 300, height = 200})
        ui.mount(ui.column{ui.button{id = 'open', text = 'Open'}}, {surface = surface})
        asked, owner = 0, {}
        surface:setScreenMap(function(point) asked = asked + 1 return m.vec2(point.x + 10, point.y + 20) end, {owner = owner})
    )");
    // clang-format on
    fixture.engine().getAccessibility().setTreeEnabled(true);
    fixture.frames(2);
    // clang-format off
    const auto hasButton = [this] {
        const auto& elements = fixture.engine().getAccessibility().getElements();
        return std::ranges::any_of(elements, [](const haylen::platform::AccessibilityElement& element) { return element.label == "Open"; });
    };
    // clang-format on
    EXPECT_TRUE(hasButton());
    EXPECT_EQ(fixture.lua("return tostring(asked > 0)"), "true");

    fixture.runLua("owner = nil collectgarbage()");
    fixture.frames(2);
    EXPECT_FALSE(hasButton());
    fixture.runLua("surface:setScreenMap(nil)");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(SurfaceTest, RefusesWrongShapesAndValues) {
    fixture.runLua("ui = require('haylen.ui')");
    EXPECT_EQ(fixture.lua("return select(2, pcall(ui.newSurface))"), "Give \"ui.newSurface\" a \"width\" and a \"height\" in pixels, or an \"output\".");
    EXPECT_EQ(fixture.lua("return select(2, pcall(ui.newSurface, {width = 0, height = 10}))"), "A surface of the UI is between 1 and 4096 pixels on each side.");
    EXPECT_EQ(fixture.lua("return select(2, pcall(ui.newSurface, {width = 10, height = 10, depth = 2}))"), "Unknown option \"depth\".");
    EXPECT_EQ(fixture.lua("return select(2, pcall(ui.mount, ui.column{}, {surface = 'panel'}))"), "The \"surface\" option must be a surface that \"ui.newSurface\" made.");
    EXPECT_EQ(fixture.lua("local surface = ui.newSurface({width = 10, height = 10}) return select(2, pcall(surface.pointer, surface, 'down', 0 / 0, 1))"), "The position of a pointer on a surface of the UI must be finite.");
}

} // namespace haylen::lua::ui
