#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>

#include "haylen/2d/graphics/DrawList2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "support/LuaFixture.hpp"
#include "support/LuaUiFixture.hpp"

namespace haylen::lua::ui {

class UiTransformTest : public ::testing::Test {
  protected:
    // What the GUIs drew in the last frame: the box around every shape, text and image and the strongest value of two color channels.
    struct Drawn {
        haylen::math::Rect2D box;
        std::uint32_t alpha = 0;
        std::uint32_t green = 0;
    };

    [[nodiscard]] static Drawn getDrawn(haylen::ui::Ui& plugin) {
        const haylen::ui::DrawListPlayer::Drawn painted = test::LuaUiFixture::inspect(plugin);
        haylen::math::Vec2 lowest{std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
        haylen::math::Vec2 highest{std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest()};
        Drawn drawn;
        // clang-format off
        const auto add = [&](const haylen::math::Rect2D& area, haylen::math::Color color) {
            lowest = haylen::math::Vec2::min(lowest, area.getMin());
            highest = haylen::math::Vec2::max(highest, area.getMax());
            const std::uint32_t packed = color.toRgba8();
            drawn.alpha = std::max(drawn.alpha, packed >> 24U);
            drawn.green = std::max(drawn.green, (packed >> 8U) & 0xFFU);
        };
        // clang-format on
        for (const haylen::graphics2d::Shape2D& shape : painted.shapes) {
            for (const haylen::math::Color color : {shape.color, shape.borderColor}) {
                add(shape.bounds, color);
            }
        }

        for (const haylen::ui::DrawListPlayer::DrawnText& text : painted.texts) {
            if (text.family == nullptr) {
                throw std::logic_error("The UI drew a text without a font.");
            }

            const std::shared_ptr<const haylen::text::Layout> laid = text.family->layout(text.content, text.style);
            for (const haylen::text::Layout::Line& line : laid->lines) {
                const haylen::math::Vec2 first = text.origin + line.box.getMin() * text.axes;
                const haylen::math::Vec2 second = text.origin + line.box.getMax() * text.axes;
                add(haylen::math::Rect2D::fromMinMax(haylen::math::Vec2::min(first, second), haylen::math::Vec2::max(first, second)), text.style.color);
            }
        }

        for (const haylen::graphics2d::DrawList2D::Image& image : painted.images) {
            add(image.area, image.tint);
        }

        drawn.box = haylen::math::Rect2D::fromMinMax(lowest, highest);
        return drawn;
    }

    // Returns where a scale around a center moves a rectangle.
    [[nodiscard]] static haylen::math::Rect2D scaleAround(const haylen::math::Rect2D& rect, haylen::math::Vec2 center, float scale) {
        return haylen::math::Rect2D::fromMinMax(center + (rect.getMin() - center) * scale, center + (rect.getMax() - center) * scale);
    }
};

// The offset moves the node where input finds it, while scale, opacity and tint reshape only what it drew.
TEST_F(UiTransformTest, MovesScalesFadesAndTintsANode) {
    test::LuaFixture fixture;
    haylen::ui::Ui& plugin = fixture.engine().getService<haylen::ui::Ui>();
    const std::shared_ptr<haylen::ui::Gui> gui = plugin.createGui({{"kind", "button"}, {"id", "title"}, {"text", "Hello there"}}, haylen::ui::Placement::Screen);
    plugin.mount(gui, 0);
    fixture.frames(2);
    const haylen::math::Rect2D plain = test::LuaUiFixture::getComponent(*gui, "title").getBounds();
    const Drawn before = getDrawn(plugin);
    EXPECT_EQ(before.alpha, 255U);

    haylen::ui::Transform& shape = *test::LuaUiFixture::getComponent(*gui, "title").getTransform();
    shape.offset = {30.0F, 10.0F};
    shape.scale = {2.0F, 2.0F};
    shape.opacity = 0.5F;
    shape.tint = {1.0F, 0.0F, 0.0F, 1.0F};
    fixture.frames(1);
    const haylen::math::Rect2D moved = test::LuaUiFixture::getComponent(*gui, "title").getBounds();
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
    haylen::ui::Ui& plugin = fixture.engine().getService<haylen::ui::Ui>();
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
    haylen::ui::Ui& plugin = fixture.engine().getService<haylen::ui::Ui>();
    // clang-format off
    const std::shared_ptr<haylen::ui::Gui> gui = plugin.createGui(haylen::core::Json::parse(R"({"kind": "column", "id": "panel", "children": [
        {"kind": "card", "id": "outside", "width": 100, "height": 40, "children": [{"kind": "label", "text": "Outside"}]},
        {"kind": "scroll", "height": 300, "children": [{"kind": "card", "id": "inside", "width": 100, "height": 40, "children": [{"kind": "label", "text": "Inside"}]}]}
    ]})"), haylen::ui::Placement::Screen);
    // clang-format on
    plugin.mount(gui, 0);
    fixture.frames(2);

    const haylen::math::Rect2D panel = gui->find("panel")->getBounds();
    const haylen::math::Rect2D outside = gui->find("outside")->getBounds();
    const haylen::math::Rect2D inside = gui->find("inside")->getBounds();
    ASSERT_TRUE(test::LuaUiFixture::hasClip(plugin, outside));
    ASSERT_TRUE(test::LuaUiFixture::hasClip(plugin, inside));

    gui->find("panel")->getTransform()->scale = {0.75F, 0.75F};
    fixture.frames(2);
    EXPECT_TRUE(test::LuaUiFixture::hasClip(plugin, scaleAround(outside, panel.getCenter(), 0.75F), 1.0F));
    EXPECT_TRUE(test::LuaUiFixture::hasClip(plugin, scaleAround(inside, panel.getCenter(), 0.75F), 1.0F));
}

// A negative scale mirrors the node, and its corners and borders keep the size of the magnitude of the scale.
TEST_F(UiTransformTest, MirrorsANodeWithANegativeScale) {
    test::LuaFixture fixture;
    haylen::ui::Ui& plugin = fixture.engine().getService<haylen::ui::Ui>();
    const std::shared_ptr<haylen::ui::Gui> gui = plugin.createGui({{"kind", "button"}, {"id", "title"}, {"text", "Hello there"}}, haylen::ui::Placement::Screen);
    plugin.mount(gui, 0);
    fixture.frames(2);
    const Drawn before = getDrawn(plugin);

    test::LuaUiFixture::getComponent(*gui, "title").getTransform()->scale = {-1.0F, 1.0F};
    fixture.frames(2);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    const haylen::ui::DrawListPlayer::Drawn painted = test::LuaUiFixture::inspect(plugin);
    ASSERT_FALSE(painted.shapes.empty());
    for (const haylen::graphics2d::Shape2D& shape : painted.shapes) {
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
    fixture.frames(4, 0.125);
    EXPECT_EQ(fixture.lua("return string.format('%.2f %.1f %.1f %.2f %s', title.opacity, title.offset.x, title.scale.x, title.tint.g, tostring(same))"), "0.50 20.0 2.0 0.50 true");
    EXPECT_EQ(fixture.lua("title.opacity = 0.25 return title.opacity"), "0.25");

    // Replacing the node releases its handle, and the tween stops before it writes again.
    fixture.runLua("doc:replaceChildren('menu', {ui.label{id = 'title', text = 'Again'}})");
    EXPECT_NE(fixture.lua("return title.opacity").find("haylen.UiTransform\" was already released."), std::string::npos);
    EXPECT_NE(fixture.lua("tween.to(title, 1, {opacity = 1})").find("Cannot tween an object that was already released."), std::string::npos);
    EXPECT_EQ(fixture.lua("return tostring(rawequal(title, doc:transform('title'))) .. ' ' .. doc:transform('title').opacity"), "false 1.0");
    fixture.frames(4, 0.125);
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

// The polygon of a transform takes a made shape, whose progress a tween moves, a table of a polygon or nil, which gives the node back the form of its style.
TEST_F(UiTransformTest, GivesANodeTheFormOfAPolygon) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        ui = require('haylen.ui')
        graphics2d = require('haylen.graphics2d')
        tween = require('haylen.tween')
        gui = ui.mount(ui.column{padding = 100, ui.button{id = 'play', width = 120, height = 120}}, {placement = 'screen'})
        transform = gui:transform('play')
        plain = transform.polygon
        morph = graphics2d.newMorph({kind = 'star', points = 6}, {kind = 'circle'})
        transform.polygon = morph
        tween.to(morph, 1, {progress = 1})
    )");
    // clang-format on
    fixture.frames(4, 0.125);
    ASSERT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(fixture.lua("return tostring(plain) .. ' ' .. tostring(transform.polygon.morph) .. ' ' .. string.format('%.2f', morph.progress)"), "nil true 0.50");
    EXPECT_EQ(fixture.lua("return tostring(transform.polygon.progress == morph.progress)"), "true");
    fixture.frames(5, 0.125);
    EXPECT_EQ(fixture.lua("return morph.progress"), "1.0");

    EXPECT_EQ(fixture.lua("transform.polygon = {points = 5, rounding = 0.2} return tostring(transform.polygon.morph)"), "false");
    EXPECT_EQ(fixture.lua("transform.polygon = nil return tostring(transform.polygon)"), "nil");
    EXPECT_NE(fixture.lua("transform.polygon = 5").find("A polygon is a shape that \"graphics2d.newPolygon\" or \"graphics2d.newMorph\" made, or a table with the options of \"graphics2d.newPolygon\"."), std::string::npos);
    EXPECT_NE(fixture.lua("transform.polygon = {sides = 5}").find("Unknown option \"sides\"."), std::string::npos);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::lua::ui
