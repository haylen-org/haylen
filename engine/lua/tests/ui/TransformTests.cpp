#include <gtest/gtest.h>

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>

#include "haylen/2d/graphics/Shape.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/plugins/UiPlugin.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Gui.hpp"
#include "support/LuaFixture.hpp"
#include "support/LuaUiFixture.hpp"

namespace haylen::lua::ui {

class UiTransformTest : public ::testing::Test {
  protected:
    // What the GUIs drew in the last frame: the box around every vertex and shape and the strongest value of two color channels.
    struct Drawn {
        haylen::math::Rect box;
        std::uint32_t alpha = 0;
        std::uint32_t green = 0;
    };

    [[nodiscard]] static Drawn getDrawn(haylen::plugins::UiPlugin& plugin) {
        const ImDrawData& data = test::LuaUiFixture::getDrawData(plugin);
        haylen::math::Vec2 lowest{std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
        haylen::math::Vec2 highest{std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest()};
        Drawn drawn;
        // clang-format off
        const auto add = [&](haylen::math::Vec2 low, haylen::math::Vec2 high, std::uint32_t color) {
            lowest = haylen::math::Vec2::min(lowest, low);
            highest = haylen::math::Vec2::max(highest, high);
            drawn.alpha = std::max(drawn.alpha, (color >> IM_COL32_A_SHIFT) & 0xFFU);
            drawn.green = std::max(drawn.green, (color >> IM_COL32_G_SHIFT) & 0xFFU);
        };
        // clang-format on
        for (const ImDrawList* list : data.CmdLists) {
            for (const ImDrawVert& vertex : list->VtxBuffer) {
                add({vertex.pos.x, vertex.pos.y}, {vertex.pos.x, vertex.pos.y}, vertex.col);
            }
        }

        for (const haylen::graphics2d::Shape& shape : plugin.getBackend().getShapes()) {
            for (const haylen::math::Color color : {shape.color, shape.borderColor}) {
                add(shape.bounds.getMin(), shape.bounds.getMax(), color.toRgba8());
            }
        }

        drawn.box = haylen::math::Rect::fromMinMax(lowest, highest);
        return drawn;
    }

    // Returns where a scale around a center moves a rectangle.
    [[nodiscard]] static haylen::math::Rect scaleAround(const haylen::math::Rect& rect, haylen::math::Vec2 center, float scale) {
        return haylen::math::Rect::fromMinMax(center + (rect.getMin() - center) * scale, center + (rect.getMax() - center) * scale);
    }
};

// The offset moves the node where input finds it, while scale, opacity and tint reshape only what it drew.
TEST_F(UiTransformTest, MovesScalesFadesAndTintsANode) {
    test::LuaFixture fixture;
    haylen::plugins::UiPlugin& plugin = fixture.engine().getService<haylen::plugins::UiPlugin>();
    const std::shared_ptr<haylen::ui::Gui> gui = plugin.createGui({{"kind", "button"}, {"id", "title"}, {"text", "Hello there"}}, haylen::ui::Placement::Screen);
    plugin.mount(gui, 0);
    fixture.frames(2);
    const haylen::math::Rect plain = test::LuaUiFixture::getComponent(*gui, "title").getBounds();
    const Drawn before = getDrawn(plugin);
    EXPECT_EQ(before.alpha, 255U);

    haylen::ui::Transform& shape = *test::LuaUiFixture::getComponent(*gui, "title").getTransform();
    shape.offset = {30.0F, 10.0F};
    shape.scale = {2.0F, 2.0F};
    shape.opacity = 0.5F;
    shape.tint = {1.0F, 0.0F, 0.0F, 1.0F};
    fixture.frames(1);
    const haylen::math::Rect moved = test::LuaUiFixture::getComponent(*gui, "title").getBounds();
    EXPECT_FLOAT_EQ(moved.x, plain.x + 30.0F);
    EXPECT_FLOAT_EQ(moved.y, plain.y + 10.0F);

    const Drawn after = getDrawn(plugin);
    EXPECT_NEAR(after.box.width, before.box.width * 2.0F, 1.0F);
    EXPECT_NEAR(after.box.getCenter().x, before.box.getCenter().x + 30.0F, 1.0F);
    EXPECT_NEAR(after.box.getCenter().y, before.box.getCenter().y + 10.0F, 1.0F);
    EXPECT_EQ(after.alpha, 128U);
    EXPECT_EQ(after.green, 0U);
}

// A node fades, tints and scales what the scroll areas inside it draw in their own windows like the rest of what it draws.
TEST_F(UiTransformTest, ReshapesWhatTheScrollAreasInsideTheNodeDraw) {
    test::LuaFixture fixture({{"content/icons/square.svg", R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100"><rect width="100" height="100" fill="#3366FF"/></svg>)"}});
    haylen::plugins::UiPlugin& plugin = fixture.engine().getService<haylen::plugins::UiPlugin>();
    const std::shared_ptr<haylen::ui::Gui> gui = plugin.createGui(haylen::core::Json::parse(R"({"kind": "column", "id": "panel", "children": [{"kind": "scroll", "height": 200, "children": [{"kind": "image", "id": "icon", "image": "icons/square.svg", "width": 64, "height": 64}]}]})"), haylen::ui::Placement::Screen);
    plugin.mount(gui, 0);
    fixture.frames(1);
    ASSERT_TRUE(fixture.frameUntil([&] { return getDrawn(plugin).alpha == 255U; }));

    test::LuaUiFixture::getComponent(*gui, "panel").getTransform()->opacity = 0.5F;
    fixture.frames(1);
    EXPECT_EQ(getDrawn(plugin).alpha, 128U);
}

// A node scales the clips that the nodes inside it draw with once, both in its own window and in the windows of the scroll areas inside it, which it reshapes whole.
TEST_F(UiTransformTest, ScalesTheClipsOfTheNodesInsideItOnce) {
    test::LuaFixture fixture;
    haylen::plugins::UiPlugin& plugin = fixture.engine().getService<haylen::plugins::UiPlugin>();
    // clang-format off
    const std::shared_ptr<haylen::ui::Gui> gui = plugin.createGui(haylen::core::Json::parse(R"({"kind": "column", "id": "panel", "children": [
        {"kind": "card", "id": "outside", "width": 100, "height": 40, "children": [{"kind": "label", "text": "Outside"}]},
        {"kind": "scroll", "height": 300, "children": [{"kind": "card", "id": "inside", "width": 100, "height": 40, "children": [{"kind": "label", "text": "Inside"}]}]}
    ]})"), haylen::ui::Placement::Screen);
    // clang-format on
    plugin.mount(gui, 0);
    fixture.frames(2);

    const haylen::math::Rect panel = gui->find("panel")->getBounds();
    const haylen::math::Rect outside = gui->find("outside")->getBounds();
    const haylen::math::Rect inside = gui->find("inside")->getBounds();
    plugin.getBackend().makeCurrent();
    ASSERT_TRUE(test::LuaUiFixture::hasClip(outside));
    ASSERT_TRUE(test::LuaUiFixture::hasClip(inside));

    gui->find("panel")->getTransform()->scale = {0.75F, 0.75F};
    fixture.frames(2);
    plugin.getBackend().makeCurrent();
    EXPECT_TRUE(test::LuaUiFixture::hasClip(scaleAround(outside, panel.getCenter(), 0.75F), 1.0F));
    EXPECT_TRUE(test::LuaUiFixture::hasClip(scaleAround(inside, panel.getCenter(), 0.75F), 1.0F));
}

// A negative scale mirrors the node, and its corners and borders keep the size of the magnitude of the scale.
TEST_F(UiTransformTest, MirrorsANodeWithANegativeScale) {
    test::LuaFixture fixture;
    haylen::plugins::UiPlugin& plugin = fixture.engine().getService<haylen::plugins::UiPlugin>();
    const std::shared_ptr<haylen::ui::Gui> gui = plugin.createGui({{"kind", "button"}, {"id", "title"}, {"text", "Hello there"}}, haylen::ui::Placement::Screen);
    plugin.mount(gui, 0);
    fixture.frames(2);
    const Drawn before = getDrawn(plugin);

    test::LuaUiFixture::getComponent(*gui, "title").getTransform()->scale = {-1.0F, 1.0F};
    fixture.frames(2);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    ASSERT_FALSE(plugin.getBackend().getShapes().empty());
    for (const haylen::graphics2d::Shape& shape : plugin.getBackend().getShapes()) {
        EXPECT_TRUE(std::ranges::all_of(shape.radii, [](float radius) { return radius >= 0.0F; }));
    }

    const Drawn mirrored = getDrawn(plugin);
    EXPECT_NEAR(mirrored.box.width, before.box.width, 1.0F);
    EXPECT_NEAR(mirrored.box.getCenter().x, before.box.getCenter().x, 1.0F);
}

TEST_F(UiTransformTest, TweensNodesNativelyFromLua) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        tween = require('haylen.tween')
        m = require('haylen.math')
        doc = ui.mount(ui.column{id = 'menu', ui.label{id = 'title', text = 'Hello'}}, {placement = 'screen'})
        title = doc:transform('title')
        same = rawequal(title, doc:transform('title'))
        tween.to(doc:transform('title'), 1, {opacity = 0, offset = m.vec2(40, 0), ['scale.x'] = 3, tint = '#FF0000'})
    )");
    // clang-format on
    fixture.frames(2, 0.25);
    EXPECT_EQ(fixture.lua("return string.format('%.2f %.1f %.1f %.2f %s', title.opacity, title.offset.x, title.scale.x, title.tint.g, tostring(same))"), "0.50 20.0 2.0 0.50 true");
    EXPECT_EQ(fixture.lua("title.opacity = 0.25 return title.opacity"), "0.25");

    // Replacing the node releases its handle, and the tween stops before it writes again.
    fixture.runLua("doc:replaceChildren('menu', {ui.label{id = 'title', text = 'Again'}})");
    EXPECT_NE(fixture.lua("return title.opacity").find("haylen.UiTransform\" was already released."), std::string::npos);
    EXPECT_NE(fixture.lua("tween.to(title, 1, {opacity = 1})").find("Cannot tween an object that was already released."), std::string::npos);
    EXPECT_EQ(fixture.lua("return tostring(rawequal(title, doc:transform('title'))) .. ' ' .. doc:transform('title').opacity"), "false 1.0");
    fixture.frames(2, 0.25);
    EXPECT_EQ(fixture.lua("return tween.size()"), "0");
    EXPECT_NE(fixture.lua("doc:transform('missing')").find("no node with the id \"missing\""), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST_F(UiTransformTest, RefusesValuesThatAreNotFinite) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        m = require('haylen.math')
        doc = ui.mount(ui.label{id = 'title', text = 'Hello'}, {placement = 'screen'})
        title = doc:transform('title')
    )");
    // clang-format on
    EXPECT_NE(fixture.lua("title.offset = m.vec2(0 / 0, 0)").find("The offset of a UI transform needs finite coordinates."), std::string::npos);
    EXPECT_NE(fixture.lua("title.scale = m.vec2(1, math.huge)").find("The scale of a UI transform needs finite coordinates."), std::string::npos);
    EXPECT_NE(fixture.lua("title.opacity = -math.huge").find("The opacity of a UI transform is a finite number."), std::string::npos);
    EXPECT_NE(fixture.lua("title.tint = m.color(0 / 0, 1, 1, 1)").find("The tint of a UI transform needs finite channels."), std::string::npos);
    EXPECT_EQ(fixture.lua("return string.format('%.1f %.1f %.1f %.1f', title.offset.x, title.scale.y, title.opacity, title.tint.r)"), "0.0 1.0 1.0 1.0");
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::lua::ui
