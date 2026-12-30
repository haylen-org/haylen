#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "haylen/2d/graphics/Box2D.hpp"
#include "haylen/2d/graphics/DrawList2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/Theme.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class SmoothEdgeTest : public ::testing::Test, public test::UiFixture {
  protected:
    // The last shape of the frame that matches, or nothing.
    template <typename Match> [[nodiscard]] std::optional<graphics2d::Shape2D> findShape(Match&& match) {
        const DrawListPlayer::Drawn drawn = inspect(getUi());
        const auto found = std::find_if(drawn.shapes.rbegin(), drawn.shapes.rend(), match);
        return found != drawn.shapes.rend() ? std::optional(*found) : std::nullopt;
    }

    // The boxes of the frame that cast a shadow.
    [[nodiscard]] std::vector<graphics2d::DrawList2D::Box> findCasters() {
        std::vector<graphics2d::DrawList2D::Box> casters = inspect(getUi()).boxes;
        std::erase_if(casters, [](const graphics2d::DrawList2D::Box& box) { return box.box.shadows.empty(); });
        return casters;
    }

    [[nodiscard]] math::Color getColor(Theme::Color role) {
        return getUi().getTheme().getColor(role);
    }

    [[nodiscard]] static std::array<float, 4> round(float radius) {
        return {radius, radius, radius, radius};
    }
};

// The ring of a focused control that a transform scales stays inside the clip around it, which scales with it, where the edge of the screen cuts the ring.
TEST_F(SmoothEdgeTest, ClipsTheFocusRingOfAScaledControlAroundItsShape) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "corner", "text": "Corner", "autofocus": true}]})");
    getComponent(*gui, "corner").getTransform()->scale = {1.5F, 1.5F};
    key(input::Key::Down);
    frames(2);

    const math::Color focus = getColor(Theme::Color::Focus);
    const std::optional<graphics2d::Shape2D> ring = findShape([&focus](const graphics2d::Shape2D& shape) { return shape.borderColor == focus; });
    ASSERT_TRUE(ring.has_value());
    const DrawListPlayer::Drawn drawn = inspect(getUi());
    const bool clippedAround = std::ranges::any_of(drawn.clips, [&ring](const math::Rect2D& clip) { return clip.contains(ring->bounds); });
    EXPECT_TRUE(clippedAround);
}

// A divider draws its line inside its bounds, on whole units.
TEST_F(SmoothEdgeTest, DrawsDividersInsideTheirBounds) {
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "label", "text": "Above"}, {"kind": "divider", "id": "rule"}, {"kind": "label", "text": "Below"}]})");
    frames(2);
    const math::Color border = getColor(Theme::Color::Border);
    const std::optional<graphics2d::Shape2D> line = findShape([&border](const graphics2d::Shape2D& shape) { return shape.color == border; });
    ASSERT_TRUE(line.has_value());
    const math::Rect2D bounds = getBounds(*gui, "rule");
    EXPECT_TRUE(bounds.contains(line->bounds)) << line->bounds.x << " " << line->bounds.y << " " << line->bounds.width << " " << line->bounds.height;
    EXPECT_EQ(line->bounds.height, getMetric(Theme::Metric::BorderWidth));
}

// The line of a splitter runs through the middle of the gap between its panes.
TEST_F(SmoothEdgeTest, CentersTheLineOfASplitterBetweenItsPanes) {
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "splitter", "height": 100, "children": [{"kind": "label", "id": "left", "text": "Left"}, {"kind": "label", "id": "right", "text": "Right"}]}]})");
    frames(2);
    const math::Color strong = getColor(Theme::Color::BorderStrong);
    const std::optional<graphics2d::Shape2D> line = findShape([&strong](const graphics2d::Shape2D& shape) { return shape.color == strong; });
    ASSERT_TRUE(line.has_value());
    const math::Rect2D left = getBounds(*gui, "left");
    EXPECT_FLOAT_EQ(line->bounds.getCenter().x, (left.getRight() + getBounds(*gui, "right").x) * 0.5F);
}

// The separators of a segmented control stand centered on the edges between its segments.
TEST_F(SmoothEdgeTest, CentersTheSeparatorsOfASegmentedControlOnTheirEdges) {
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "segmentedControl", "id": "view", "width": 600, "items": [{"id": "a", "text": "A"}, {"id": "b", "text": "B"}, {"id": "c", "text": "C"}], "selected": "a"}]})");
    frames(2);
    const math::Color accent = getColor(Theme::Color::Accent);
    const math::Color border = getColor(Theme::Color::Border);
    const std::optional<graphics2d::Shape2D> chosen = findShape([&accent](const graphics2d::Shape2D& shape) { return shape.color == accent; });
    const std::optional<graphics2d::Shape2D> separator = findShape([&border](const graphics2d::Shape2D& shape) { return shape.color == border; });
    ASSERT_TRUE(chosen.has_value() && separator.has_value());
    EXPECT_FLOAT_EQ(separator->bounds.getCenter().x, std::floor(chosen->bounds.x + chosen->bounds.width * 2.0F));
}

// The picked segment of a flat control is a pill inset from the border of the track, with all its corners concentric with the corners of the track, wherever it stands.
TEST_F(SmoothEdgeTest, InsetsThePickedSegmentAsAPillConcentricWithTheTrack) {
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "segmentedControl", "id": "view", "width": 600, "items": [{"id": "a", "text": "A"}, {"id": "b", "text": "B"}, {"id": "c", "text": "C"}], "selected": "b"}]})");
    frames(2);
    const math::Color accent = getColor(Theme::Color::Accent);
    const std::optional<graphics2d::Shape2D> chosen = findShape([&accent](const graphics2d::Shape2D& shape) { return shape.color == accent; });
    ASSERT_TRUE(chosen.has_value());
    const math::Rect2D track = getBounds(*gui, "view");
    const float inset = getMetric(Theme::Metric::BorderWidth) + getMetric(Theme::Metric::ToggleKnobInset);
    EXPECT_FLOAT_EQ(chosen->bounds.y, track.y + inset);
    EXPECT_FLOAT_EQ(chosen->bounds.getBottom(), track.getBottom() - inset);
    EXPECT_EQ(chosen->radii, round(getMetric(Theme::Metric::ControlRadius) - inset));
}

// A cooldown wider than its dial draws its backdrop as the circle of the dial, never as a pill across its whole width.
TEST_F(SmoothEdgeTest, DrawsTheBackdropOfACooldownAsItsDial) {
    auto gui = mount(R"({"kind": "column", "align": "start", "children": [{"kind": "circularProgress", "id": "cooldown", "variant": "cooldown", "value": 0.5, "size": 96, "width": 200}]})");
    frames(2);
    const math::Color backdrop = getColor(Theme::Color::AccentBackground);
    const std::optional<graphics2d::Shape2D> dial = findShape([&backdrop](const graphics2d::Shape2D& shape) { return shape.color == backdrop; });
    ASSERT_TRUE(dial.has_value());
    EXPECT_EQ(dial->bounds.width, dial->bounds.height);
    EXPECT_EQ(dial->bounds.getCenter(), getBounds(*gui, "cooldown").getCenter());
}

// A selected row inside a card rounds the corners it shares with the card concentric with the corners of the card, so the gap between the two curves stays even, and keeps the radius of rows elsewhere.
TEST_F(SmoothEdgeTest, RoundsTheCornersOfARowConcentricWithTheCardAroundIt) {
    const char* items = R"([{"id": "home", "text": "Home"}, {"id": "work", "text": "Work"}, {"id": "studio", "text": "Studio"}])";
    const float panel = getUi().getTheme().getMetric(Theme::Metric::PanelRadius);
    const float row = getUi().getTheme().getMetric(Theme::Metric::ControlRadius) * 0.5F;
    const math::Color selection = getUi().getTheme().getColor(Theme::Color::Selection);
    // clang-format off
    const auto selectedRadii = [&](const std::string& json) {
        auto gui = mount(json);
        frames(2);
        const std::optional<graphics2d::Shape2D> shape = findShape([&selection](const graphics2d::Shape2D& drawn) { return drawn.color == selection; });
        getUi().unmount(*gui);
        return shape ? shape->radii : std::array<float, 4>{};
    };
    // clang-format on

    const std::array<float, 4> first = selectedRadii(std::string(R"({"kind": "column", "align": "start", "children": [{"kind": "card", "padding": 6, "width": 400, "children": [{"kind": "list", "selected": "home", "items": )") + items + "}]}]}");
    EXPECT_NEAR(first[0], panel - 6.0F, 0.01F);
    EXPECT_NEAR(first[1], panel - 6.0F, 0.01F);
    EXPECT_NEAR(first[2], row, 0.01F);
    EXPECT_NEAR(first[3], row, 0.01F);

    const std::array<float, 4> last = selectedRadii(std::string(R"({"kind": "column", "align": "start", "children": [{"kind": "card", "padding": 6, "width": 400, "children": [{"kind": "list", "selected": "studio", "items": )") + items + "}]}]}");
    EXPECT_NEAR(last[0], row, 0.01F);
    EXPECT_NEAR(last[2], panel - 6.0F, 0.01F);
    EXPECT_NEAR(last[3], panel - 6.0F, 0.01F);

    const std::array<float, 4> plain = selectedRadii(std::string(R"({"kind": "column", "width": 400, "children": [{"kind": "list", "selected": "home", "items": )") + items + "}]}");
    EXPECT_EQ(plain, (std::array<float, 4>{row, row, row, row}));
}

// Every curved control draws through shapes whose edges the shader covers exactly, so a frame of them uploads no vertices at all.
TEST_F(SmoothEdgeTest, DrawsTheCurvesOfControlsAsShapes) {
    // clang-format off
    mount(R"({"kind": "column", "padding": 20, "gap": 12, "children": [
        {"kind": "button", "text": "Play"}, {"kind": "button", "text": "Go", "variant": "primary"},
        {"kind": "toggle", "text": "Sound", "checked": true}, {"kind": "checkbox", "text": "Hints", "checked": true},
        {"kind": "radioGroup", "items": [{"id": "easy", "text": "Easy"}, {"id": "hard", "text": "Hard"}], "selected": "easy"},
        {"kind": "slider", "value": 0.5}, {"kind": "progress", "value": 0.5}, {"kind": "circularProgress", "value": 0.4},
        {"kind": "circularProgress", "value": 0.4, "variant": "cooldown"}, {"kind": "busyIndicator"},
        {"kind": "badge", "text": "3"}, {"kind": "chip", "text": "Wood", "removable": true}, {"kind": "statusIndicator", "text": "Online"},
        {"kind": "avatar", "name": "Ana Souza"}, {"kind": "card", "children": [{"kind": "label", "text": "Card"}]}
    ]})");
    // clang-format on
    frames(2);
    EXPECT_EQ(getEngine().getService<haylen::graphics2d::Renderer2D>().getStats().vertices, 0U);
    EXPECT_GE(inspect(getUi()).shapes.size(), 25U);
}

// A surface fills and borders one shape, so its border follows its corners on the same edge, without a seam between the fill and the border.
TEST_F(SmoothEdgeTest, PaintsTheFillAndTheBorderOfASurfaceInOneShape) {
    const std::shared_ptr<Gui> gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "button", "id": "play", "text": "Play"}]})");
    frames(2);
    const math::Rect2D bounds = getBounds(*gui, "play");
    const std::optional<graphics2d::Shape2D> surface = findShape([&bounds](const graphics2d::Shape2D& shape) { return shape.bounds == bounds; });
    ASSERT_TRUE(surface.has_value());
    EXPECT_EQ(surface->radii, round(std::min(getMetric(Theme::Metric::ControlRadius), bounds.height * 0.5F)));
    EXPECT_EQ(surface->color, getColor(Theme::Color::Raised));
    EXPECT_EQ(surface->borderColor, getColor(Theme::Color::Border));
    EXPECT_FLOAT_EQ(surface->borderWidth, getMetric(Theme::Metric::BorderWidth));
}

// The focus ring is the border of a shape the gap away from the control, with corners concentric to the corners of the control.
TEST_F(SmoothEdgeTest, RoundsTheFocusRingAroundTheCornersOfItsControl) {
    const std::shared_ptr<Gui> gui = mount(R"({"kind": "column", "padding": 40, "children": [{"kind": "button", "id": "play", "text": "Play", "autofocus": true}]})");
    key(input::Key::Right);
    frames(1);
    const math::Color focus = getColor(Theme::Color::Focus);
    const std::optional<graphics2d::Shape2D> ring = findShape([focus](const graphics2d::Shape2D& shape) { return shape.borderColor == focus; });
    ASSERT_TRUE(ring.has_value());
    const float reach = getMetric(Theme::Metric::FocusGap) + getMetric(Theme::Metric::FocusWidth);
    EXPECT_EQ(ring->bounds, getBounds(*gui, "play").expanded(reach));
    EXPECT_EQ(ring->radii, round(getMetric(Theme::Metric::ControlRadius) + reach));
    EXPECT_FLOAT_EQ(ring->borderWidth, getMetric(Theme::Metric::FocusWidth));
    EXPECT_EQ(ring->color.a, 0.0F);
}

// A floating surface casts one shadow, the surface moved down by the offset and blurred by the size of the shadow, as the shadow of a box that draws around the surface alone, so nothing of it shows through a dialog that fades in.
TEST_F(SmoothEdgeTest, CastsOneSoftShadowAroundFloatingSurfaces) {
    const std::shared_ptr<Gui> gui = mount(R"({"kind": "dialog", "id": "quit", "title": "Quit?", "message": "Progress is saved.", "buttons": [{"id": "no", "text": "Stay"}]})");
    frames(30);
    const std::vector<graphics2d::DrawList2D::Box> casters = findCasters();
    ASSERT_EQ(casters.size(), 1U);
    EXPECT_EQ(casters[0].rect, getBounds(*gui, "quit"));
    EXPECT_FALSE(casters[0].box.background.color.a > 0.0F);
    for (const graphics2d::Box2D::Corner& corner : casters[0].box.corners) {
        EXPECT_EQ(corner.radius, (math::Vec2{getMetric(Theme::Metric::PanelRadius), getMetric(Theme::Metric::PanelRadius)}));
    }

    const graphics2d::Box2D::Shadow& shadow = casters[0].box.shadows.front();
    EXPECT_FALSE(shadow.inset);
    EXPECT_EQ(shadow.color, getColor(Theme::Color::Shadow));
    EXPECT_EQ(shadow.blur, getMetric(Theme::Metric::ShadowSize));
    EXPECT_EQ(shadow.offset, (math::Vec2{0.0F, getMetric(Theme::Metric::ShadowOffset)}));
    EXPECT_FALSE(findShape([](const graphics2d::Shape2D& shape) { return shape.softness > 0.0F; }).has_value());
}

// A message floats lower than dialogs and windows, so it casts a smaller, nearer and lighter shadow than theirs.
TEST_F(SmoothEdgeTest, CastsALowShadowAroundAMessage) {
    static_cast<void>(getUi().getNavigation().showMessage({{"text", "Saved"}, {"duration", 0}}));
    frames(30);
    const std::vector<graphics2d::DrawList2D::Box> casters = findCasters();
    ASSERT_EQ(casters.size(), 1U);
    const graphics2d::Box2D::Shadow& shadow = casters[0].box.shadows.front();
    EXPECT_GT(shadow.blur, 0.0F);
    EXPECT_LT(shadow.blur, getMetric(Theme::Metric::ShadowSize));
    EXPECT_LT(shadow.offset.y, getMetric(Theme::Metric::ShadowOffset));
    EXPECT_LT(shadow.color.a, getColor(Theme::Color::Shadow).a);
}

// A switch shades its track the way buttons shade their fill: with the hover color under the pointer and with the pressed color while it is held, in both of its states.
TEST_F(SmoothEdgeTest, ShadesTheTrackOfAHeldSwitchWithThePressedColor) {
    const std::shared_ptr<Gui> gui = mount(R"({"kind": "column", "padding": 40, "children": [{"kind": "toggle", "id": "sound"}]})");
    frames(2);
    // clang-format off
    const auto shaded = [this](Theme::Color base, Theme::Color layer) {
        const math::Color under = getColor(base);
        const math::Color over = getColor(layer);
        return math::Color{under.r + (over.r - under.r) * over.a, under.g + (over.g - under.g) * over.a, under.b + (over.b - under.b) * over.a, std::max(under.a, over.a)};
    };
    // clang-format on
    const math::Vec2 knob = getBounds(*gui, "sound").getMin() + math::Vec2{20.0F, getBounds(*gui, "sound").height * 0.5F};
    // clang-format off
    const auto drawn = [this](math::Color color) {
        return findShape([&color](const graphics2d::Shape2D& shape) {
            return std::fabs(shape.color.r - color.r) < 1e-4F && std::fabs(shape.color.g - color.g) < 1e-4F && std::fabs(shape.color.b - color.b) < 1e-4F && std::fabs(shape.color.a - color.a) < 1e-4F;
        }).has_value();
    };
    // clang-format on

    pointer(platform::Event::Type::MouseMove, knob);
    frames(2);
    EXPECT_TRUE(drawn(shaded(Theme::Color::Track, Theme::Color::Hover)));
    pointer(platform::Event::Type::MouseDown, knob);
    frames(2);
    EXPECT_TRUE(drawn(shaded(Theme::Color::Track, Theme::Color::Pressed)));
    pointer(platform::Event::Type::MouseUp, knob);
    frames(30);
    pointer(platform::Event::Type::MouseDown, knob);
    frames(2);
    EXPECT_TRUE(drawn(shaded(Theme::Color::Accent, Theme::Color::Pressed)));
}

} // namespace haylen::ui
