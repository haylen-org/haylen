#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/GamepadButton.hpp"
#include "haylen/input/GamepadState.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/InputClock.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Placement.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class LayoutTest : public ::testing::Test, public test::UiFixture {
  protected:
    // The fade that the last frame pushed over the area, or none.
    [[nodiscard]] const Backend::Fade* findFade(const math::Rect2D& area) {
        const std::span<const Backend::Fade> fades = getUi().getBackend().getFades();
        const auto found = std::ranges::find(fades, area, &Backend::Fade::area);
        return found != fades.end() ? &*found : nullptr;
    }

    // Drags a finger or a pen up from the center of a node by 80 units over 20 frames and lifts it, and returns how far the content of the node moved up.
    float dragUp(const Gui& gui, const std::string& area, const std::string& content, bool fromPen) {
        const math::Vec2 start = getBounds(gui, area).getCenter();
        const float top = getBounds(gui, content).y;
        touch(platform::Event::Type::TouchBegan, 1, start, fromPen);
        frames(2);
        for (int step = 1; step <= 20; ++step) {
            touch(platform::Event::Type::TouchMoved, 1, start - math::Vec2{0.0F, 4.0F * static_cast<float>(step)}, fromPen);
            frames();
        }

        const float moved = top - getBounds(gui, content).y;
        touch(platform::Event::Type::TouchEnded, 1, start - math::Vec2{0.0F, 80.0F}, fromPen);
        frames(2);
        return moved;
    }
};

TEST_F(LayoutTest, DistributesFreeSpaceWithEveryJustify) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "row", "id": "row", "width": 1000, "height": 100, "gap": 0, "children": [
        {"kind": "spacer", "id": "a", "width": 100, "height": 100},
        {"kind": "spacer", "id": "b", "width": 100, "height": 100},
        {"kind": "spacer", "id": "c", "width": 100, "height": 100}
    ]}]})");
    // clang-format on
    const std::array<std::pair<std::string, std::array<float, 3>>, 6> expected{{
        {"start", {0.0F, 100.0F, 200.0F}},
        {"center", {350.0F, 450.0F, 550.0F}},
        {"end", {700.0F, 800.0F, 900.0F}},
        {"spaceBetween", {0.0F, 450.0F, 900.0F}},
        {"spaceAround", {117.0F, 450.0F, 783.0F}},
        {"spaceEvenly", {175.0F, 450.0F, 725.0F}},
    }};

    for (const auto& [justify, places] : expected) {
        gui->set("row", {{"justify", justify}});
        frames();
        EXPECT_EQ(getBounds(*gui, "a").x, places[0]) << justify;
        EXPECT_EQ(getBounds(*gui, "b").x, places[1]) << justify;
        EXPECT_EQ(getBounds(*gui, "c").x, places[2]) << justify;
    }
}

TEST_F(LayoutTest, AlignsChildrenWithAlignItemsUnlessTheyAlignThemselves) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "row", "height": 300, "alignItems": "end", "gap": 0, "children": [
        {"kind": "spacer", "id": "low", "width": 100, "height": 100},
        {"kind": "spacer", "id": "high", "width": 100, "height": 100, "align": "start"},
        {"kind": "spacer", "id": "tall", "width": 100, "align": "stretch", "maxHeight": 250}
    ]}]})");
    // clang-format on
    EXPECT_EQ(getBounds(*gui, "low").y, 200.0F);
    EXPECT_EQ(getBounds(*gui, "high").y, 0.0F);
    EXPECT_EQ(getBounds(*gui, "tall"), (math::Rect2D{200.0F, 0.0F, 100.0F, 250.0F}));
}

TEST_F(LayoutTest, GrowsChildrenWithinTheirMinimumAndMaximumSizes) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [
        {"kind": "row", "width": 1000, "height": 50, "gap": 0, "children": [
            {"kind": "spacer", "id": "capped", "grow": 1, "maxWidth": 200},
            {"kind": "spacer", "id": "rest", "grow": 1},
            {"kind": "spacer", "id": "fixed", "width": 100}
        ]},
        {"kind": "row", "width": 1000, "height": 50, "gap": 0, "children": [
            {"kind": "spacer", "id": "wide", "grow": 1, "minWidth": 600},
            {"kind": "spacer", "id": "narrow", "grow": 1}
        ]},
        {"kind": "row", "width": 1000, "height": 50, "gap": 0, "children": [
            {"kind": "spacer", "id": "one", "grow": 1},
            {"kind": "spacer", "id": "three", "grow": 3}
        ]},
        {"kind": "row", "width": 500, "height": 50, "gap": 0, "children": [
            {"kind": "spacer", "id": "most", "grow": 1, "maxWidth": 100},
            {"kind": "spacer", "id": "least", "grow": 1, "minWidth": 300}
        ]},
        {"kind": "scroll", "id": "low", "height": 0, "minHeight": 120, "children": [{"kind": "spacer", "height": 300}]},
        {"kind": "spacer", "id": "broad", "align": "start", "width": 900, "maxWidth": 400, "height": 20}
    ]})");
    // clang-format on
    EXPECT_EQ(getBounds(*gui, "capped").width, 200.0F);
    EXPECT_EQ(getBounds(*gui, "rest").width, 700.0F);
    EXPECT_EQ(getBounds(*gui, "fixed").x, 900.0F);
    EXPECT_EQ(getBounds(*gui, "wide").width, 600.0F);
    EXPECT_EQ(getBounds(*gui, "narrow").width, 400.0F);
    EXPECT_EQ(getBounds(*gui, "one").width, 250.0F);
    EXPECT_EQ(getBounds(*gui, "three").width, 750.0F);
    EXPECT_EQ(getBounds(*gui, "most").width, 100.0F);
    EXPECT_EQ(getBounds(*gui, "least").width, 400.0F);

    // The bounds hold a size of its own too.
    EXPECT_EQ(getBounds(*gui, "low").height, 120.0F);
    EXPECT_EQ(getBounds(*gui, "broad").width, 400.0F);
}

// The help under a small control in a row keeps its line, so it never wraps over what lies under the field.
TEST_F(LayoutTest, KeepsTheRoomOfTheHelpOfAFormFieldAroundASmallControl) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "width": 900, "children": [{"kind": "row", "children": [
        {"kind": "formField", "id": "field", "label": "Alerts", "help": "Tells you when a friend joins the island", "children": [{"kind": "toggle", "id": "alerts", "align": "start"}]}
    ]}]})");
    // clang-format on
    EXPECT_GT(getBounds(*gui, "field").width, getBounds(*gui, "alerts").width * 2.0F);
}

// A node with a fixed size of zero and a grow factor takes the room the others leave, such as a scroll that fills a panel under its title.
TEST_F(LayoutTest, GrowsANodeWhoseFixedSizeIsZero) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "column", "height": 500, "gap": 0, "children": [
        {"kind": "label", "id": "title", "text": "Title"},
        {"kind": "scroll", "id": "scroll", "grow": 1, "height": 0, "children": [{"kind": "column", "children": [{"kind": "label", "id": "inside", "text": "Inside"}]}]}
    ]}]})");
    // clang-format on
    frames(2);
    EXPECT_EQ(getBounds(*gui, "scroll").height, 500.0F - getBounds(*gui, "title").height);
    EXPECT_FALSE(getBounds(*gui, "inside").isEmpty());
}

// A scroll stretches its child across the other axis within the size bounds of the child, such as a form that keeps its maximum width on a wide screen, or places it at the alignment the child sets.
TEST_F(LayoutTest, BoundsAndAlignsTheChildOfAScroll) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "gap": 0, "children": [
        {"kind": "scroll", "id": "page", "width": 1000, "height": 200, "children": [{"kind": "column", "id": "form", "maxWidth": 600, "children": [{"kind": "spacer", "height": 50}]}]},
        {"kind": "scroll", "id": "centered", "width": 1000, "height": 200, "children": [{"kind": "column", "id": "card", "width": 400, "align": "center", "children": [{"kind": "spacer", "height": 50}]}]},
        {"kind": "scroll", "id": "shelf", "axis": "horizontal", "width": 300, "height": 200, "children": [{"kind": "row", "id": "covers", "maxHeight": 120, "children": [{"kind": "spacer", "width": 800, "height": 100}]}]},
        {"kind": "scroll", "id": "strip", "axis": "horizontal", "width": 300, "height": 200, "children": [{"kind": "row", "id": "tall", "children": [{"kind": "spacer", "width": 800, "height": 100}]}]}
    ]})");
    // clang-format on
    frames(2);
    EXPECT_EQ(getBounds(*gui, "form"), (math::Rect2D{getBounds(*gui, "page").x, getBounds(*gui, "page").y, 600.0F, 50.0F}));
    EXPECT_EQ(getBounds(*gui, "card").x, getBounds(*gui, "centered").x + 300.0F);
    EXPECT_EQ(getBounds(*gui, "card").width, 400.0F);
    EXPECT_EQ(getBounds(*gui, "covers").height, 120.0F);
    EXPECT_EQ(getBounds(*gui, "tall").height, 200.0F);
}

// A control with a width of its own keeps it inside a form field and stands at the start of the field, on the right in a right-to-left UI.
TEST_F(LayoutTest, KeepsTheWidthOfTheControlOfAFormField) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "id": "page", "width": 800, "children": [
        {"kind": "formField", "id": "rows", "label": "Rows", "children": [{"kind": "textArea", "id": "narrow", "width": 220}]},
        {"kind": "formField", "label": "Name", "children": [{"kind": "textField", "id": "bounded", "maxWidth": 300}]},
        {"kind": "formField", "label": "City", "children": [{"kind": "textField", "id": "wide"}]}
    ]})");
    // clang-format on
    frames(2);
    EXPECT_EQ(getBounds(*gui, "narrow").width, 220.0F);
    EXPECT_EQ(getBounds(*gui, "narrow").x, getBounds(*gui, "rows").x);
    EXPECT_EQ(getBounds(*gui, "bounded").width, 300.0F);
    EXPECT_EQ(getBounds(*gui, "wide").width, getBounds(*gui, "rows").width);

    gui->set("page", {{"direction", "rightToLeft"}});
    frames(2);
    EXPECT_EQ(getBounds(*gui, "narrow").width, 220.0F);
    EXPECT_EQ(getBounds(*gui, "narrow").getRight(), getBounds(*gui, "rows").getRight());
}

// A change inside a node of a fixed size lays out only that node, in the theme, the style and the bound of the text scale of the nodes around it, and nothing of theirs reaches the GUIs that lay out after it.
TEST_F(LayoutTest, LaysOutAChangeUnderTheNodesAroundItAlone) {
    getUi().addTheme(getEngine(), core::JsonReader(core::Json::parse(R"({"name": "tall", "metrics": {"controlHeight": 200}})"), "theme.json"));
    // clang-format off
    auto page = mount(R"({"kind": "column", "theme": "tall", "maxTextScale": 1, "style": {"size": 40}, "children": [
        {"kind": "stack", "width": 400, "height": 300, "children": [{"kind": "label", "id": "line", "text": "One", "align": "start"}]}
    ]})");
    // clang-format on
    auto other = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "play", "text": "Play", "align": "start"}]})", Placement::Screen, 1);
    getUi().setTextScale(2.0F);
    frames(2);
    const float line = getBounds(*page, "line").height;
    const float play = getBounds(*other, "play").height;

    page->set("line", {{"text", "Two"}});
    other->set("play", {{"text", "Go"}});
    frames(2);
    EXPECT_EQ(getBounds(*page, "line").height, line);
    EXPECT_EQ(getBounds(*other, "play").height, play);
}

// A scroll that fills stretches a child shorter than its area to the whole area, so the children that grow share the room, and scrolls the child once it is longer.
TEST_F(LayoutTest, FillsTheAreaOfAScrollWithAShorterChild) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "scroll", "id": "page", "fill": true, "height": 500, "children": [{"kind": "column", "gap": 0, "children": [
        {"kind": "spacer", "id": "top", "height": 100},
        {"kind": "spacer", "id": "growing", "grow": 1},
        {"kind": "spacer", "id": "bottom", "height": 100}
    ]}]}]})");
    // clang-format on
    frames(2);
    EXPECT_EQ(getBounds(*gui, "growing").height, 300.0F);
    EXPECT_EQ(getBounds(*gui, "bottom").y, 400.0F);

    gui->set("top", {{"height", 800}});
    frames(2);
    EXPECT_EQ(getBounds(*gui, "growing").height, 0.0F);
    EXPECT_EQ(getBounds(*gui, "bottom").y, 800.0F);

    gui->set("page", {{"fill", false}});
    gui->set("top", {{"height", 100}});
    frames(2);
    EXPECT_EQ(getBounds(*gui, "bottom").y, 100.0F);
}

// An area that scrolls fades the alpha of its content out along each edge where the content continues, and only there, as strongly as the share of the length of the fade that the content continues past that edge.
TEST_F(LayoutTest, FadesTheEdgesOfAScrollWhereTheContentContinues) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "scroll", "id": "area", "height": 300, "children": [{"kind": "column", "children": [{"kind": "spacer", "height": 900}]}]}]})");
    frames(2);
    const math::Rect2D area = getBounds(*gui, "area");
    const float length = getUi().getTheme().getMetric(Theme::Metric::ScrollFade);
    const Backend::Fade* fade = findFade(area);
    ASSERT_NE(fade, nullptr);
    EXPECT_EQ(fade->edges.length, length);
    EXPECT_EQ(fade->edges.top, 0.0F);
    EXPECT_EQ(fade->edges.bottom, 1.0F);
    EXPECT_EQ(fade->edges.left + fade->edges.right, 0.0F);

    gui->command(getUi().getContext(), "area", "scrollTo", core::Json{{"offset", length * 0.25F}, {"animated", false}});
    frames(2);
    fade = findFade(area);
    ASSERT_NE(fade, nullptr);
    EXPECT_FLOAT_EQ(fade->edges.top, 0.25F);
    EXPECT_EQ(fade->edges.bottom, 1.0F);

    gui->command(getUi().getContext(), "area", "scrollTo", core::Json{{"offset", 600}, {"animated", false}});
    frames(2);
    fade = findFade(area);
    ASSERT_NE(fade, nullptr);
    EXPECT_EQ(fade->edges.top, 1.0F);
    EXPECT_EQ(fade->edges.bottom, 0.0F);
}

// An edge that falls in the gap between two rows has nothing on it to fade, so the fade ends with the row before the gap and the person still sees that the content continues. The fade comes back to the edge as the next row comes in.
TEST_F(LayoutTest, FadesTheLastRowOfAScrollWhoseEdgeFallsBetweenTwoRows) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "scroll", "id": "area", "height": 230, "children": [{"kind": "column", "gap": 20, "children": [
        {"kind": "spacer", "height": 100}, {"kind": "spacer", "height": 100}, {"kind": "spacer", "height": 100}, {"kind": "spacer", "height": 100}, {"kind": "spacer", "height": 100}
    ]}]}]})");
    // clang-format on
    frames(2);
    const math::Rect2D area = getBounds(*gui, "area");
    const Backend::Fade* fade = findFade({area.x, area.y, area.width, 220.0F});
    ASSERT_NE(fade, nullptr);
    EXPECT_EQ(fade->edges.bottom, 1.0F);

    gui->command(getUi().getContext(), "area", "scrollTo", core::Json{{"offset", 25}, {"animated", false}});
    frames(2);
    EXPECT_NE(findFade({area.x, area.y, area.width, 225.0F}), nullptr);

    gui->command(getUi().getContext(), "area", "scrollTo", core::Json{{"offset", 110}, {"animated", false}});
    frames(2);
    fade = findFade({area.x, area.y + 10.0F, area.width, 220.0F});
    ASSERT_NE(fade, nullptr);
    EXPECT_EQ(fade->edges.top, 1.0F);
}

// A scroll fades nothing at an edge where its content rests, and pushes no fade at all while its content fits inside it, so a list that the player has not moved shows nothing at its start and a list that fits costs nothing.
TEST_F(LayoutTest, DrawsNoFadeWhereTheContentRestsOrFits) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "scroll", "id": "long", "height": 300, "children": [{"kind": "column", "children": [{"kind": "spacer", "height": 900}]}]}]})");
    frames(2);
    const Backend::Fade* fade = findFade(getBounds(*gui, "long"));
    ASSERT_NE(fade, nullptr);
    EXPECT_EQ(fade->edges.top, 0.0F);

    gui->set("long", {{"height", 1000}});
    frames(2);
    EXPECT_TRUE(getUi().getBackend().getFades().empty());
}

// A list that scrolls across inside a page that scrolls down fades along its own axis inside the fade of the page, which the renderer multiplies with its own.
TEST_F(LayoutTest, FadesNestedScrollsAlongTheirOwnAxes) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "scroll", "id": "page", "height": 300, "children": [{"kind": "column", "children": [
        {"kind": "scroll", "id": "shelf", "axis": "horizontal", "height": 100, "children": [{"kind": "row", "children": [{"kind": "spacer", "width": 3000, "height": 100}]}]},
        {"kind": "spacer", "height": 900}
    ]}]}]})");
    // clang-format on
    frames(2);
    const std::span<const Backend::Fade> fades = getUi().getBackend().getFades();
    ASSERT_EQ(fades.size(), 2U);
    EXPECT_EQ(fades[0].area, getBounds(*gui, "page"));
    EXPECT_EQ(fades[0].edges.bottom, 1.0F);
    EXPECT_EQ(fades[0].edges.right, 0.0F);
    EXPECT_EQ(fades[1].area, getBounds(*gui, "shelf"));
    EXPECT_EQ(fades[1].edges.right, 1.0F);
    EXPECT_EQ(fades[1].edges.bottom, 0.0F);
}

TEST_F(LayoutTest, KeepsMarginsAroundChildrenAndPaddingInsideContainers) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": [5, 6, 7, 8], "gap": 4, "children": [
        {"kind": "spacer", "id": "first", "width": 100, "height": 50, "margin": [10, 20, 30, 40]},
        {"kind": "spacer", "id": "second", "width": 100, "height": 50},
        {"kind": "row", "id": "row", "gap": 0, "children": [
            {"kind": "spacer", "id": "left", "width": 100, "height": 50, "margin": [0, 12]},
            {"kind": "spacer", "id": "right", "width": 100, "height": 50}
        ]}
    ]})");
    // clang-format on
    EXPECT_EQ(getBounds(*gui, "first"), (math::Rect2D{8.0F + 40.0F, 5.0F + 10.0F, 100.0F, 50.0F}));
    EXPECT_EQ(getBounds(*gui, "second").y, 5.0F + 10.0F + 50.0F + 30.0F + 4.0F);
    EXPECT_EQ(getBounds(*gui, "left").x, 8.0F + 12.0F);
    EXPECT_EQ(getBounds(*gui, "right").x, 8.0F + 12.0F + 100.0F + 12.0F);
    EXPECT_EQ(getBounds(*gui, "row").width, 1920.0F - 8.0F - 6.0F);
}

TEST_F(LayoutTest, WrapsRowsIntoLines) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "row", "id": "row", "width": 500, "wrap": true, "gap": 10, "lineGap": 20, "justify": "center", "children": [
        {"kind": "spacer", "id": "a", "width": 150, "height": 40},
        {"kind": "spacer", "id": "b", "width": 150, "height": 40},
        {"kind": "spacer", "id": "c", "width": 150, "height": 40},
        {"kind": "spacer", "id": "d", "width": 150, "height": 40},
        {"kind": "spacer", "id": "e", "width": 150, "height": 60}
    ]}]})");
    // clang-format on
    EXPECT_EQ(getBounds(*gui, "a").getMin(), math::Vec2(15.0F, 0.0F));
    EXPECT_EQ(getBounds(*gui, "c").x, 15.0F + 320.0F);
    EXPECT_EQ(getBounds(*gui, "d").getMin(), math::Vec2(95.0F, 70.0F));
    EXPECT_EQ(getBounds(*gui, "e").getMin(), math::Vec2(255.0F, 60.0F));
    EXPECT_EQ(getBounds(*gui, "row").height, 40.0F + 20.0F + 60.0F);
    EXPECT_THROW(gui->set("row", {{"wrap", "yes"}}), std::invalid_argument);
}

// A child that grows stays on its line while its minimum width fits when its content is wider than the whole row, which no line shows whole, and takes the room the line leaves.
TEST_F(LayoutTest, WrapsAGrowingChildOnlyWhenItsMinimumWidthDoesNotFit) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "row", "id": "row", "width": 1000, "wrap": true, "gap": 20, "children": [
        {"kind": "spacer", "id": "fixed", "width": 400, "height": 100},
        {"kind": "column", "id": "growing", "grow": 1, "children": [{"kind": "label", "wrap": false, "text": "A line of text far wider than the room the first child leaves on the row, which would push it to a line of its own"}]}
    ]}]})");
    // clang-format on
    EXPECT_EQ(getBounds(*gui, "growing").x, 420.0F);
    EXPECT_EQ(getBounds(*gui, "growing").width, 580.0F);
    EXPECT_LT(getBounds(*gui, "growing").y, 100.0F);

    gui->set("growing", {{"minWidth", 700}});
    frames();
    EXPECT_EQ(getBounds(*gui, "growing").getMin(), math::Vec2(0.0F, 100.0F + 20.0F));
    EXPECT_EQ(getBounds(*gui, "growing").width, 1000.0F);
}

// A child that would leave a child that grows too narrow for its content, such as cards whose titles grow with the text size of the system, starts a line of its own, and the children of each line share its room.
TEST_F(LayoutTest, WrapsAChildThatWouldSqueezeTheContentOfAGrowingChild) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "row", "id": "row", "width": 500, "wrap": true, "gap": 20, "lineGap": 10, "children": [
        {"kind": "column", "id": "a", "grow": 1, "children": [{"kind": "spacer", "id": "content", "width": 200, "height": 50}]},
        {"kind": "column", "id": "b", "grow": 1, "children": [{"kind": "spacer", "width": 200, "height": 50}]},
        {"kind": "column", "id": "c", "grow": 1, "children": [{"kind": "spacer", "width": 200, "height": 50}]}
    ]}]})");
    // clang-format on
    EXPECT_EQ(getBounds(*gui, "a"), (math::Rect2D{0.0F, 0.0F, 240.0F, 50.0F}));
    EXPECT_EQ(getBounds(*gui, "b"), (math::Rect2D{260.0F, 0.0F, 240.0F, 50.0F}));
    EXPECT_EQ(getBounds(*gui, "c"), (math::Rect2D{0.0F, 60.0F, 500.0F, 50.0F}));
    EXPECT_EQ(getBounds(*gui, "row").height, 110.0F);

    gui->set("content", {{"width", 260}});
    frames();
    EXPECT_EQ(getBounds(*gui, "a"), (math::Rect2D{0.0F, 0.0F, 500.0F, 50.0F}));
    EXPECT_EQ(getBounds(*gui, "b").getMin(), math::Vec2(0.0F, 60.0F));
    EXPECT_EQ(getBounds(*gui, "c").getMin(), math::Vec2(260.0F, 60.0F));
}

// Text that wraps measures no narrower than its widest word, so cards whose one-word titles no longer fit side by side, as at the largest text sizes, take more lines of the row instead of breaking their words.
TEST_F(LayoutTest, WrapsCardsWhoseWordsNoLongerFitSideBySide) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [
        {"kind": "label", "id": "word", "align": "start", "font": "title", "text": "Unbreakable"},
        {"kind": "card", "id": "single", "align": "start", "children": [{"kind": "label", "font": "title", "text": "Unbreakable"}]},
        {"kind": "row", "id": "row", "wrap": true, "gap": 20, "lineGap": 10, "children": [
            {"kind": "card", "id": "a", "grow": 1, "children": [{"kind": "label", "font": "title", "text": "Unbreakable"}]},
            {"kind": "card", "id": "b", "grow": 1, "children": [{"kind": "label", "font": "title", "text": "Unbreakable"}]},
            {"kind": "card", "id": "c", "grow": 1, "children": [{"kind": "label", "font": "title", "text": "Unbreakable"}]}
        ]}
    ]})");
    // clang-format on
    const float card = getBounds(*gui, "single").width;
    const float height = getBounds(*gui, "single").height;
    const float word = getBounds(*gui, "word").width;
    gui->set("row", {{"width", std::ceil(card * 2.5F + 40.0F)}});
    frames();
    EXPECT_EQ(getBounds(*gui, "a").y, getBounds(*gui, "b").y);
    EXPECT_GT(getBounds(*gui, "c").y, getBounds(*gui, "a").y);
    EXPECT_GE(getBounds(*gui, "a").width, word);
    EXPECT_EQ(getBounds(*gui, "c").width, getBounds(*gui, "row").width);

    // A card that takes more room than the narrow share it was tried at is as tall as its word on one line, and a card that breaks its word because no line shows it whole is as tall as its lines.
    for (const char* id : {"a", "b", "c"}) {
        EXPECT_EQ(getBounds(*gui, id).height, height) << id;
    }

    gui->set("row", {{"width", std::ceil(card * 0.75F)}});
    frames();
    EXPECT_GT(getBounds(*gui, "a").height, height);
    gui->set("row", {{"width", std::ceil(card * 2.5F + 40.0F)}});
    frames();
    EXPECT_EQ(getBounds(*gui, "a").height, height);
}

// A cell of a grid is as tall as its text at the width of the cell, so a word that breaks in narrow cells stands on one line again once the grid gives its cells more room, with the cells stretched or not.
TEST_F(LayoutTest, MeasuresAWordAgainWhenTheCellsOfAGridGrow) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [
        {"kind": "label", "id": "word", "align": "start", "font": "title", "text": "Unbreakable"},
        {"kind": "grid", "id": "grid", "columns": 2, "gap": 0, "children": [
            {"kind": "label", "id": "start", "align": "start", "font": "title", "text": "Unbreakable"},
            {"kind": "label", "id": "stretched", "align": "stretch", "font": "title", "text": "Unbreakable"}
        ]}
    ]})");
    // clang-format on
    const math::Rect2D word = getBounds(*gui, "word");
    gui->set("grid", {{"width", word.width}});
    frames();
    EXPECT_GT(getBounds(*gui, "start").height, word.height);
    EXPECT_GT(getBounds(*gui, "stretched").height, word.height);

    gui->set("grid", {{"width", word.width * 3.0F}});
    frames();
    EXPECT_EQ(getBounds(*gui, "start").height, word.height);
    EXPECT_EQ(getBounds(*gui, "stretched").height, word.height);
}

// The lines of a wrapped row share the height the row has beyond their own, so children that stretch fill it.
TEST_F(LayoutTest, StretchesTheLinesOfAWrappedRowOverItsHeight) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "row", "id": "row", "width": 500, "height": 400, "wrap": true, "gap": 10, "lineGap": 20, "children": [
        {"kind": "spacer", "id": "a", "width": 300, "height": 40, "align": "stretch"},
        {"kind": "spacer", "id": "b", "width": 300, "height": 60},
        {"kind": "column", "id": "c", "width": 300, "align": "stretch", "children": [{"kind": "spacer", "height": 20}]}
    ]}]})");
    // clang-format on
    const float extra = (400.0F - 40.0F - 60.0F - 20.0F - 20.0F * 2.0F) / 3.0F;
    EXPECT_EQ(getBounds(*gui, "a"), (math::Rect2D{0.0F, 0.0F, 300.0F, 40.0F}));
    EXPECT_EQ(getBounds(*gui, "b").height, 60.0F);
    EXPECT_EQ(getBounds(*gui, "c").y, std::floor(40.0F + extra + 20.0F + 60.0F + extra + 20.0F));
    EXPECT_NEAR(getBounds(*gui, "c").height, 20.0F + extra, 1.0F);
}

// A line takes at most `maxItemsPerLine` children, and `alignLines` places the lines in the height the row has beyond their own.
TEST_F(LayoutTest, LimitsTheChildrenOfALineAndAlignsTheLines) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "row", "id": "row", "width": 500, "height": 300, "wrap": true, "gap": 10, "lineGap": 20, "maxItemsPerLine": 2, "alignLines": "center", "children": [
        {"kind": "spacer", "id": "a", "width": 100, "height": 40},
        {"kind": "spacer", "id": "b", "width": 100, "height": 40},
        {"kind": "spacer", "id": "c", "width": 100, "height": 40}
    ]}]})");
    // clang-format on
    EXPECT_EQ(getBounds(*gui, "a").getMin(), math::Vec2(0.0F, 100.0F));
    EXPECT_EQ(getBounds(*gui, "b").getMin(), math::Vec2(110.0F, 100.0F));
    EXPECT_EQ(getBounds(*gui, "c").getMin(), math::Vec2(0.0F, 160.0F));

    gui->set("row", {{"alignLines", "end"}});
    frames();
    EXPECT_EQ(getBounds(*gui, "a").y, 200.0F);
    EXPECT_EQ(getBounds(*gui, "c").y, 260.0F);

    gui->set("row", {{"alignLines", "spaceBetween"}});
    frames();
    EXPECT_EQ(getBounds(*gui, "a").y, 0.0F);
    EXPECT_EQ(getBounds(*gui, "c").y, 260.0F);

    gui->set("row", {{"alignLines", "spaceAround"}});
    frames();
    EXPECT_EQ(getBounds(*gui, "a").y, 50.0F);
    EXPECT_EQ(getBounds(*gui, "c").y, 210.0F);

    gui->set("row", {{"alignLines", "start"}, {"maxItemsPerLine", 0}});
    frames();
    EXPECT_EQ(getBounds(*gui, "c").getMin(), math::Vec2(220.0F, 0.0F));
    EXPECT_THROW(gui->set("row", {{"alignLines", "baseline"}}), std::invalid_argument);
    EXPECT_THROW(gui->set("row", {{"maxItemsPerLine", -1}}), std::invalid_argument);
}

// A column that wraps breaks its children into lines beside each other at its height, and measures as wide as its lines.
TEST_F(LayoutTest, WrapsColumnsIntoLinesBesideEachOther) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "column", "id": "column", "align": "start", "height": 200, "wrap": true, "gap": 10, "lineGap": 20, "alignLines": "start", "children": [
        {"kind": "spacer", "id": "a", "width": 80, "height": 60},
        {"kind": "spacer", "id": "b", "width": 80, "height": 60},
        {"kind": "spacer", "id": "c", "width": 80, "height": 60},
        {"kind": "spacer", "id": "d", "width": 80, "height": 60}
    ]}]})");
    // clang-format on
    EXPECT_EQ(getBounds(*gui, "a").getMin(), math::Vec2(0.0F, 0.0F));
    EXPECT_EQ(getBounds(*gui, "b").getMin(), math::Vec2(0.0F, 70.0F));
    EXPECT_EQ(getBounds(*gui, "c").getMin(), math::Vec2(0.0F, 140.0F));
    EXPECT_EQ(getBounds(*gui, "d").getMin(), math::Vec2(100.0F, 0.0F));
    EXPECT_EQ(getBounds(*gui, "column").width, 80.0F + 20.0F + 80.0F);

    gui->set("column", {{"maxItemsPerLine", 2}});
    frames();
    EXPECT_EQ(getBounds(*gui, "c").getMin(), math::Vec2(100.0F, 0.0F));
    EXPECT_EQ(getBounds(*gui, "d").getMin(), math::Vec2(100.0F, 70.0F));
}

// Lines taller than their row and children taller than their panel are cut at its edges instead of drawing over what lies around it.
TEST_F(LayoutTest, ClipsWhatOverflowsPanelsAndWrappedRows) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 40, "gap": 40, "children": [
        {"kind": "panel", "id": "panel", "height": 150, "children": [{"kind": "label", "text": "Top"}, {"kind": "spacer", "height": 200}, {"kind": "label", "text": "Past the edge"}]},
        {"kind": "row", "id": "row", "width": 400, "height": 100, "wrap": true, "children": [
            {"kind": "label", "width": 300, "text": "First"}, {"kind": "spacer", "width": 300, "height": 120}, {"kind": "label", "width": 300, "text": "Third"}
        ]}
    ]})");
    // clang-format on
    frames(2);
    const float reach = getUi().getTheme().getMetric(Theme::Metric::FocusGap) + getUi().getTheme().getMetric(Theme::Metric::FocusWidth);
    EXPECT_TRUE(hasClip(getUi(), getBounds(*gui, "panel")));
    EXPECT_TRUE(hasClip(getUi(), getBounds(*gui, "row").expanded(reach)));
}

TEST_F(LayoutTest, PlacesGridCellsAndAlignsChildrenInBothDirections) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "grid", "id": "grid", "width": 420, "columns": 2, "gap": 20, "rowGap": 30, "children": [
        {"kind": "spacer", "id": "tall", "height": 100},
        {"kind": "spacer", "id": "small", "width": 50, "height": 40, "align": "center"},
        {"kind": "spacer", "id": "corner", "width": 50, "height": 40, "align": "end"},
        {"kind": "spacer", "id": "filled", "height": 80}
    ]}]})");
    // clang-format on
    EXPECT_EQ(getBounds(*gui, "tall"), (math::Rect2D{0.0F, 0.0F, 200.0F, 100.0F}));
    EXPECT_EQ(getBounds(*gui, "small"), (math::Rect2D{220.0F + 75.0F, 30.0F, 50.0F, 40.0F}));
    EXPECT_EQ(getBounds(*gui, "corner"), (math::Rect2D{150.0F, 130.0F + 40.0F, 50.0F, 40.0F}));
    EXPECT_EQ(getBounds(*gui, "filled"), (math::Rect2D{220.0F, 130.0F, 200.0F, 80.0F}));
    EXPECT_EQ(getBounds(*gui, "grid").height, 100.0F + 30.0F + 80.0F);
}

TEST_F(LayoutTest, FitsGridColumnsToTheMinimumColumnWidth) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "grid", "id": "grid", "width": 1000, "minColumnWidth": 300, "gap": 20, "children": [
        {"kind": "spacer", "id": "a", "height": 50}, {"kind": "spacer", "id": "b", "height": 50}, {"kind": "spacer", "id": "c", "height": 50}
    ]}]})");
    // clang-format on
    EXPECT_EQ(getBounds(*gui, "c").y, 0.0F);
    EXPECT_EQ(getBounds(*gui, "a").width, (1000.0F - 40.0F) / 3.0F);

    gui->set("grid", {{"width", 900}});
    frames();
    EXPECT_EQ(getBounds(*gui, "c").getMin(), math::Vec2(0.0F, 70.0F));
    EXPECT_EQ(getBounds(*gui, "a").width, 440.0F);

    gui->set("grid", {{"width", 1000}, {"columns", 2}});
    frames();
    EXPECT_EQ(getBounds(*gui, "c").y, 70.0F);
}

// A minimum column width far below a unit fits more columns than any count holds, so the grid stops at its limit of columns, whose edges lie on the pixels of the screen.
TEST_F(LayoutTest, BoundsTheColumnsOfATinyMinimumColumnWidth) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "grid", "id": "grid", "width": 1000, "minColumnWidth": 1e-7, "gap": 0, "children": [
        {"kind": "spacer", "id": "a", "height": 50}, {"kind": "spacer", "id": "b", "height": 50}
    ]}]})");
    // clang-format on
    EXPECT_EQ(getBounds(*gui, "a").width, std::round(1000.0F / 64.0F));
    EXPECT_EQ(getBounds(*gui, "b").y, 0.0F);
}

TEST_F(LayoutTest, StacksChildrenAndPlacesThemInBothDirections) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "stack", "width": 400, "height": 300, "alignItems": "center", "children": [
        {"kind": "spacer", "id": "middle", "width": 100, "height": 100},
        {"kind": "spacer", "id": "corner", "width": 100, "height": 100, "align": "end"},
        {"kind": "spacer", "id": "band", "align": "stretch", "maxWidth": 200, "minHeight": 400}
    ]}]})");
    // clang-format on
    EXPECT_EQ(getBounds(*gui, "middle"), (math::Rect2D{150.0F, 100.0F, 100.0F, 100.0F}));
    EXPECT_EQ(getBounds(*gui, "corner"), (math::Rect2D{300.0F, 200.0F, 100.0F, 100.0F}));
    EXPECT_EQ(getBounds(*gui, "band"), (math::Rect2D{0.0F, 0.0F, 200.0F, 300.0F}));
}

TEST_F(LayoutTest, KeepsTheAspectRatio) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [
        {"kind": "column", "width": 800, "children": [{"kind": "spacer", "id": "wide", "aspectRatio": 2}]},
        {"kind": "spacer", "id": "high", "height": 100, "aspectRatio": 0.5},
        {"kind": "stack", "width": 400, "height": 400, "children": [{"kind": "spacer", "id": "fitted", "align": "stretch", "aspectRatio": 2}]}
    ]})");
    // clang-format on
    EXPECT_EQ(getBounds(*gui, "wide").getSize(), math::Vec2(800.0F, 400.0F));
    EXPECT_EQ(getBounds(*gui, "high").getSize(), math::Vec2(50.0F, 100.0F));
    const math::Rect2D stack = getBounds(*gui, "fitted");
    EXPECT_EQ(stack.getSize(), math::Vec2(400.0F, 200.0F));
    EXPECT_EQ(stack.y, getBounds(*gui, "high").getBottom() + 16.0F + 100.0F);
    EXPECT_THROW(gui->set("high", {{"aspectRatio", 0}}), std::invalid_argument);
}

// A finger that flicks past the slop and lifts before the next frame still flings the scroll.
TEST_F(LayoutTest, FlingsAScrollWithAFlickThatLiftsBeforeTheScrollTookIt) {
    auto gui = mount(R"({"kind": "scroll", "id": "page", "width": 600, "height": 400, "children": [{"kind": "column", "id": "content", "children": [{"kind": "spacer", "height": 4000}]}]})");
    const math::Vec2 center = getBounds(*gui, "page").getCenter();
    const float top = getBounds(*gui, "content").y;
    touch(platform::Event::Type::TouchBegan, 1, center + math::Vec2{0.0F, 100.0F});
    frames(2);

    touch(platform::Event::Type::TouchMoved, 1, center);
    touch(platform::Event::Type::TouchEnded, 1, center);
    frames(60);
    EXPECT_LT(getBounds(*gui, "content").y, top - 300.0F);
}

// A finger that lands, flicks and lifts within one frame flings the scroll as far as on a device that draws every step, also while a field edits.
TEST_F(LayoutTest, FlingsAScrollWithAFlickWithinOneFrame) {
    for (const bool edits : {false, true}) {
        auto gui = mount(R"({"kind": "column", "children": [{"kind": "textField", "id": "name", "width": 300}, {"kind": "scroll", "id": "page", "width": 600, "height": 400, "children": [{"kind": "column", "id": "content", "children": [{"kind": "spacer", "height": 4000}]}]}]})");
        if (edits) {
            gui->command(getUi().getContext(), "name", "focus", core::Json::object());
            frames(3);
        }

        const math::Vec2 center = getBounds(*gui, "page").getCenter();
        const float top = getBounds(*gui, "content").y;
        // The samples of the finger lie 12 milliseconds apart, as a panel of 83 hertz reports them, and the frame draws after the last one.
        const std::uint64_t lifted = platform::InputClock::now();
        // clang-format off
        const auto send = [&](platform::Event::Type type, int step) {
            platform::Event event;
            event.type = type;
            event.time = lifted - static_cast<std::uint64_t>(5 - step) * 12'000'000U;
            event.touchCount = 1;
            const graphics::Viewport& viewport = getEngine().getService<graphics::Viewport>();
            event.touches[0] = {.id = 1, .position = viewport.toFramebuffer(center + math::Vec2{0.0F, 100.0F - 50.0F * static_cast<float>(std::min(step, 4))} + viewport.getVisibleRect().getMin()), .changed = true};
            getEngine().handleEvent(event);
        };
        // clang-format on
        send(platform::Event::Type::TouchBegan, 0);
        for (int step = 1; step <= 4; ++step) {
            send(platform::Event::Type::TouchMoved, step);
        }

        send(platform::Event::Type::TouchEnded, 5);
        frames(4);
        EXPECT_LT(getBounds(*gui, "content").y, top - 150.0F) << "The content does not follow the finger while a field edits: " << edits;
        frames(60);
        EXPECT_LT(getBounds(*gui, "content").y, top - 300.0F) << "The content does not fling while a field edits: " << edits;
        getUi().unmount(*gui);
        frames(2);
    }
}

// A finger that lands on a scroll that glides stops it where it is and drags it back as far as the finger moves.
TEST_F(LayoutTest, StopsTheGlideOfAScrollUnderAFingerThatLands) {
    auto gui = mount(R"({"kind": "scroll", "id": "page", "width": 600, "height": 400, "children": [{"kind": "column", "id": "content", "children": [{"kind": "spacer", "height": 4000}]}]})");
    const math::Vec2 center = getBounds(*gui, "page").getCenter();
    touch(platform::Event::Type::TouchBegan, 1, center + math::Vec2{0.0F, 150.0F});
    frames(2);

    for (int step = 1; step <= 6; ++step) {
        touch(platform::Event::Type::TouchMoved, 1, center + math::Vec2{0.0F, 150.0F - 50.0F * static_cast<float>(step)});
        frames();
    }

    touch(platform::Event::Type::TouchEnded, 1, center - math::Vec2{0.0F, 150.0F});
    frames(5);
    const float gliding = getBounds(*gui, "content").y;
    frames();
    ASSERT_LT(getBounds(*gui, "content").y, gliding - 10.0F);

    touch(platform::Event::Type::TouchBegan, 2, center);
    frames(2);
    const float caught = getBounds(*gui, "content").y;
    frames(3);
    EXPECT_FLOAT_EQ(getBounds(*gui, "content").y, caught);

    for (int step = 1; step <= 20; ++step) {
        touch(platform::Event::Type::TouchMoved, 2, center + math::Vec2{0.0F, 5.0F * static_cast<float>(step)});
        frames();
    }

    EXPECT_NEAR(getBounds(*gui, "content").y - caught, 100.0F, 0.5F);
    touch(platform::Event::Type::TouchEnded, 2, center + math::Vec2{0.0F, 100.0F});
    frames(2);
}

// A pen that touches the screen scrolls an area as a finger does, while an area that turns the scrolling of pens off stays still under a pen and still scrolls under a finger.
TEST_F(LayoutTest, ScrollsUnderAPenAsUnderAFingerUnlessTheAreaTurnsPensOff) {
    // clang-format off
    auto gui = mount(R"({"kind": "row", "children": [
        {"kind": "scroll", "id": "inks", "width": 300, "height": 400, "children": [{"kind": "column", "id": "inkRows", "children": [{"kind": "spacer", "height": 4000}]}]},
        {"kind": "scroll", "id": "pads", "width": 300, "height": 400, "penScrolls": false, "children": [{"kind": "column", "id": "padRows", "children": [{"kind": "spacer", "height": 4000}]}]}
    ]})");
    // clang-format on

    EXPECT_GT(dragUp(*gui, "inks", "inkRows", true), 40.0F);
    EXPECT_EQ(dragUp(*gui, "pads", "padRows", true), 0.0F);
    EXPECT_GT(dragUp(*gui, "pads", "padRows", false), 40.0F);
}

// A finger that presses a text field of a list and then drags slowly scrolls the list, as on a phone, where only a tap edits the field.
TEST_F(LayoutTest, ScrollsAListThatAFingerDragsFromOneOfItsFields) {
    auto gui = mount(R"({"kind": "scroll", "id": "page", "width": 600, "height": 400, "children": [{"kind": "column", "id": "content", "children": [{"kind": "textField", "id": "name"}, {"kind": "spacer", "height": 4000}]}]})");
    const math::Vec2 field = getBounds(*gui, "name").getCenter();
    const float top = getBounds(*gui, "content").y;
    touch(platform::Event::Type::TouchBegan, 1, field);
    frames(10);

    for (int step = 1; step <= 20; ++step) {
        touch(platform::Event::Type::TouchMoved, 1, field - math::Vec2{0.0F, 4.0F * static_cast<float>(step)});
        frames();
    }

    EXPECT_LT(getBounds(*gui, "content").y, top - 40.0F);
    touch(platform::Event::Type::TouchEnded, 1, field - math::Vec2{0.0F, 80.0F});
    frames(2);
}

TEST_F(LayoutTest, StretchesAScrollPulledPastItsStartAndSpringsBack) {
    auto gui = mount(R"({"kind": "scroll", "id": "page", "width": 600, "height": 400, "children": [{"kind": "column", "id": "content", "children": [{"kind": "spacer", "height": 4000}]}]})");
    const math::Vec2 center = getBounds(*gui, "page").getCenter();
    const float top = getBounds(*gui, "content").y;
    touch(platform::Event::Type::TouchBegan, 1, center);
    frames();

    for (int step = 1; step <= 6; ++step) {
        touch(platform::Event::Type::TouchMoved, 1, center + math::Vec2{0.0F, 30.0F * static_cast<float>(step)});
        frames();
    }

    const float stretched = getBounds(*gui, "content").y - top;
    EXPECT_GT(stretched, 20.0F);
    EXPECT_LT(stretched, 150.0F);
    touch(platform::Event::Type::TouchEnded, 1, center + math::Vec2{0.0F, 180.0F});
    frames(60);
    EXPECT_EQ(getBounds(*gui, "content").y, top);
}

// A settings row placed at the width it measures keeps its label column whole and gives its control the width it asked for after the gap.
TEST_F(LayoutTest, PlacesASettingsRowAtTheWidthItMeasures) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "align": "start", "children": [
        {"kind": "settingsRow", "id": "volume", "label": "Volume", "children": [{"kind": "slider", "id": "level", "value": 0.5, "width": 600}]},
        {"kind": "settingsRow", "id": "music", "label": "Music", "children": [{"kind": "button", "text": "On"}]}
    ]})");
    // clang-format on
    frames(2);
    EXPECT_EQ(getBounds(*gui, "level").width, 600.0F);
    EXPECT_GE(getBounds(*gui, "music").width, getUi().getTheme().getMetric(Theme::Metric::SettingsLabelWidth) * 2.0F);
}

// A control whose longest value does not fit beside the label column takes room from the label, and lies below the label once the two do not fit side by side, while a width of the app grows with the text only as far as the value needs and the room goes.
TEST_F(LayoutTest, ShowsTheWholeValueOfTheControlOfASettingsRow) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [
        {"kind": "stepper", "id": "alone", "align": "start", "items": [{"id": "a", "text": "Easy"}, {"id": "b", "text": "Normal"}]},
        {"kind": "label", "id": "text", "align": "start", "text": "Difficulty"},
        {"kind": "settingsRow", "id": "row", "label": "Difficulty", "children": [{"kind": "stepper", "id": "level", "width": 300, "items": [{"id": "a", "text": "Easy"}, {"id": "b", "text": "Normal"}]}]},
        {"kind": "numberField", "id": "number", "align": "start", "width": 240, "value": 12.5, "max": 40, "decimals": 1},
        {"kind": "column", "id": "room", "width": 240, "align": "start", "children": [{"kind": "stepper", "id": "held", "width": 200, "items": [{"id": "a", "text": "Very difficult"}]}]}
    ]})");
    // clang-format on
    frames(2);
    EXPECT_EQ(getBounds(*gui, "level").width, 300.0F);
    EXPECT_EQ(getBounds(*gui, "number").width, 240.0F);
    const float least = getBounds(*gui, "alone").width;
    const float label = getBounds(*gui, "text").width;
    const float spacing = getMetric(Theme::Metric::ItemSpacing);

    // The row leaves the label its one line and the control its value.
    gui->set("row", {{"width", label + spacing + least + 4.0F}});
    frames(2);
    EXPECT_GE(getBounds(*gui, "level").width, least);
    EXPECT_GE(getBounds(*gui, "level").x, label + spacing - 1.0F);
    EXPECT_LT(getBounds(*gui, "level").y, getBounds(*gui, "row").getCenter().y);

    gui->set("row", {{"width", least + 20.0F}});
    frames(2);
    const math::Rect2D row = getBounds(*gui, "row");
    const math::Rect2D below = getBounds(*gui, "level");
    EXPECT_EQ(below.x, row.x);
    EXPECT_GE(below.width, least);
    EXPECT_GE(below.y, row.y + getBounds(*gui, "text").height);
    EXPECT_LE(below.getBottom(), row.getBottom());

    gui->set("row", {{"width", 1000}});
    getUi().setTextScale(3.0F);
    frames(2);
    EXPECT_GE(getBounds(*gui, "level").width, getBounds(*gui, "alone").width);
    EXPECT_GT(getBounds(*gui, "number").width, 240.0F);
    EXPECT_EQ(getBounds(*gui, "held").width, 240.0F);
    getUi().setTextScale(1.0F);
}

// A number field that would no longer show its number beside the other children of a row that wraps takes a line of its own.
TEST_F(LayoutTest, WrapsANumberFieldThatItsRowWouldCut) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "row", "id": "row", "width": 1000, "wrap": true, "children": [{"kind": "slider", "id": "track", "grow": 1}, {"kind": "numberField", "id": "number", "grow": 1, "value": 12.5, "decimals": 2}]}]})");
    frames(2);
    EXPECT_EQ(getBounds(*gui, "number").getCenter().y, getBounds(*gui, "track").getCenter().y);

    gui->set("row", {{"width", 300}});
    frames(2);
    EXPECT_GE(getBounds(*gui, "number").y, getBounds(*gui, "track").getBottom());
    EXPECT_EQ(getBounds(*gui, "number").width, 300.0F);
}

// A child that grows in a row is as tall as its content at the width it draws at, whatever its own width, in a row of one line and in one that wraps.
TEST_F(LayoutTest, MeasuresAGrowingChildAtTheWidthItDrawsAt) {
    for (const std::string_view wrap : {"false", "true"}) {
        // clang-format off
        const auto measure = [&](std::string_view width) {
            auto gui = mount(std::format(R"({{"kind": "column", "align": "start", "children": [{{"kind": "row", "id": "row", "width": 600, "wrap": {}, "children": [{{"kind": "label", "id": "text", "grow": 1, {}"text": "The tide comes in twice a day and leaves the harbor dry until the evening, when the boats come home."}}]}}]}})", wrap, width));
            frames(2);
            const float height = getBounds(*gui, "row").height;
            EXPECT_EQ(getBounds(*gui, "text").width, 600.0F) << wrap << ' ' << width;
            getUi().unmount(*gui);
            return height;
        };
        // clang-format on

        const float natural = measure("");
        EXPECT_EQ(measure(R"("width": 0, )"), natural) << wrap;
        EXPECT_EQ(measure(R"("width": 2000, )"), natural) << wrap;
    }
}

// A container of one line keeps a number field inside its edges, however narrow it is.
TEST_F(LayoutTest, KeepsANumberFieldInsideAContainerNarrowerThanItsNumber) {
    for (const std::string_view container : {R"("kind": "row")", R"("kind": "row", "wrap": true)", R"("kind": "column", "align": "start")", R"("kind": "stack")", R"("kind": "formField", "label": "Amount")"}) {
        for (const int grow : {0, 1}) {
            auto gui = mount(std::format(R"({{"kind": "column", "align": "start", "children": [{{{}, "id": "narrow", "width": 90, "children": [{{"kind": "numberField", "id": "number", "grow": {}, "value": 12.5, "decimals": 2}}]}}]}})", container, grow));
            frames(2);
            EXPECT_EQ(getBounds(*gui, "number").x, getBounds(*gui, "narrow").x) << container << ' ' << grow;
            EXPECT_EQ(getBounds(*gui, "number").width, 90.0F) << container << ' ' << grow;
            getUi().unmount(*gui);
        }
    }
}

// A table and a tree draw only the rows near the view, and the row with the focus keeps it wherever the wheel scrolls them, so the next direction shows that row again and the one after it goes on from there, while Tab goes on at once.
TEST_F(LayoutTest, KeepsTheFocusOnARowThatTheWheelScrolledFarAway) {
    for (const std::string_view kind : {"table", "tree"}) {
        core::Json rows = core::Json::array();
        for (int row = 0; row < 500; ++row) {
            const std::string name = std::format("Row {}", row);
            rows.push_back(kind == "table" ? core::Json{{"id", std::format("r{}", row)}, {"cells", {name}}} : core::Json{{"id", std::format("r{}", row)}, {"text", name}});
        }

        core::Json list{{"kind", kind}, {"id", "rows"}, {kind == "table" ? "rows" : "items", std::move(rows)}};
        if (kind == "table") {
            list["columns"] = core::Json::array({{{"text", "Name"}}});
        }

        const auto gui = mount(core::Json{{"kind", "scroll"}, {"id", "view"}, {"width", 400}, {"height", 300}, {"children", core::Json::array({list})}}.dump());
        frames(2);
        const math::Vec2 center = getBounds(*gui, "view").getCenter();
        click({center.x, findDrawnText(getUi(), "Row 1").origin.y + 4.0F});
        EXPECT_EQ(findLastEvent("select").value.at("item"), "r1") << kind;

        wheel(center, -9000.0F, 0.0F, true);
        frames(kSettleFrames);
        EXPECT_LT(getBounds(*gui, "rows").y, -8000.0F) << kind;
        EXPECT_THROW(static_cast<void>(findDrawnText(getUi(), "Row 2")), std::logic_error) << kind;

        key(input::Key::Down);
        frames(kSettleFrames);
        EXPECT_NO_THROW(static_cast<void>(findDrawnText(getUi(), "Row 1"))) << kind;
        key(input::Key::Down);
        frames(2);
        key(input::Key::Enter);
        EXPECT_EQ(findLastEvent("select").value.at("item"), "r2") << kind;
        EXPECT_NO_THROW(static_cast<void>(findDrawnText(getUi(), "Row 2"))) << kind;

        // Tab moves on at once from the row out of view, to the one after it.
        wheel(center, -9000.0F, 0.0F, true);
        frames(kSettleFrames);
        key(input::Key::Tab);
        frames(kSettleFrames);
        EXPECT_NO_THROW(static_cast<void>(findDrawnText(getUi(), "Row 3"))) << kind;
        key(input::Key::Enter);
        EXPECT_EQ(findLastEvent("select").value.at("item"), "r3") << kind;
        getUi().unmount(*gui);
        frames(2);
    }
}

// The columns of a table keep to the table while they fit, and scroll sideways once the text scale makes them wider than it. A direction that stays down scrolls them to their end, and only the next press moves the focus on.
TEST_F(LayoutTest, ScrollsATableWhoseColumnsNoLongerFitSideways) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [
        {"kind": "row", "children": [
            {"kind": "table", "id": "table", "width": 300, "columns": [{"text": "Name"}, {"text": "Score", "width": 120}], "rows": [{"id": "ana", "cells": ["Ana", "120"]}]},
            {"kind": "button", "id": "next", "text": "Next"}
        ]}
    ]})");
    // clang-format on
    frames(2);
    const math::Vec2 middle = getBounds(*gui, "table").getCenter();
    const float still = findDrawnText(getUi(), "Score").origin.x;
    EXPECT_NEAR(still - findDrawnText(getUi(), "Name").origin.x, 180.0F, 0.5F);
    wheel(middle, 0.0F, -40.0F, true);
    frames(10);
    EXPECT_EQ(findDrawnText(getUi(), "Score").origin.x, still);

    getUi().setTextScale(2.0F);
    frames(3);
    const float grown = findDrawnText(getUi(), "Score").origin.x;
    EXPECT_EQ(findDrawnText(getUi(), "120").origin.x, grown);
    wheel(getBounds(*gui, "table").getCenter(), 0.0F, -40.0F, true);
    frames(10);
    EXPECT_NEAR(findDrawnText(getUi(), "Score").origin.x, grown - 40.0F, 1.0F);
    EXPECT_EQ(findDrawnText(getUi(), "120").origin.x, findDrawnText(getUi(), "Score").origin.x);

    wheel(getBounds(*gui, "table").getCenter(), 0.0F, 40.0F, true);
    frames(10);
    const math::Rect2D table = getBounds(*gui, "table");
    click({table.getCenter().x, table.getBottom() - 8.0F});
    input::GamepadState pad{.connected = true};
    pad.buttons[static_cast<std::size_t>(input::GamepadButton::DpadRight)] = true;
    getFixture().device().setGamepad(0, pad);
    frames(120);
    EXPECT_LT(findDrawnText(getUi(), "Score").origin.x, grown - 1.0F);
    EXPECT_FALSE(isFocused(*gui, "next"));
    getFixture().device().setGamepad(0, input::GamepadState{.connected = true});
    frames(4);
    button(input::GamepadButton::DpadRight);
    EXPECT_TRUE(isFocused(*gui, "next"));
    getUi().setTextScale(1.0F);
}

// An empty state with a message alone is as tall as its message, without the line of an empty title.
TEST_F(LayoutTest, LeavesTheEmptyPartsOfAnEmptyStateOut) {
    auto gui = mount(R"({"kind": "column", "align": "start", "children": [{"kind": "emptyState", "id": "alone", "message": "Nothing here"}, {"kind": "label", "id": "same", "text": "Nothing here"}]})");
    frames(2);
    EXPECT_EQ(getBounds(*gui, "alone").height, getBounds(*gui, "same").height);
}

// The title and the message of an empty state wrap at the reading width of the theme, centered, however wide the empty state is.
TEST_F(LayoutTest, WrapsTheTextOfAnEmptyStateAtTheReadingWidth) {
    const std::string message = "A message long enough to run across the whole width of a wide screen if nothing held it back to a comfortable width for reading it";
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "emptyState", "id": "empty", "title": "Nothing yet", "message": ")" + message + R"("}]})");
    frames(2);
    const float reading = getUi().getTheme().getMetric(Theme::Metric::ReadingWidth);
    const math::Rect2D bounds = getBounds(*gui, "empty");
    EXPECT_EQ(bounds.width, 1920.0F);
    const DrawListPlayer::Drawn drawn = inspect(getUi());
    bool found = false;
    for (const DrawListPlayer::DrawnText& text : drawn.texts) {
        if (text.content == message) {
            found = true;
            EXPECT_LE(text.style.maxWidth, reading);
            EXPECT_GE(text.origin.x, bounds.getCenter().x - reading * 0.5F - 1.0F);
        }
    }

    EXPECT_TRUE(found);
}

// The sliders of a column that show their values keep tracks of one length whatever their ends, since each keeps at least the value width of the theme for its value.
TEST_F(LayoutTest, LinesUpTheTracksOfSlidersThatShowTheirValues) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "column", "width": 600, "alignItems": "stretch", "children": [
        {"kind": "slider", "value": 0.2, "showValue": true},
        {"kind": "slider", "value": 30, "min": 0, "max": 300, "decimals": 0, "showValue": true},
        {"kind": "slider", "value": 3, "min": 1, "max": 9, "decimals": 0, "showValue": true}
    ]}]})");
    // clang-format on
    frames(2);
    const Theme& theme = getUi().getTheme();
    std::vector<float> tracks;
    const DrawListPlayer::Drawn drawn = inspect(getUi());
    for (const graphics2d::Shape2D& shape : drawn.shapes) {
        if (shape.color == theme.getColor(Theme::Color::BorderStrong) && shape.bounds.height == theme.getMetric(Theme::Metric::SliderTrackHeight)) {
            tracks.push_back(shape.bounds.width);
        }
    }

    ASSERT_EQ(tracks.size(), 3U);
    EXPECT_EQ(tracks[0], tracks[1]);
    EXPECT_EQ(tracks[1], tracks[2]);
}

// The label of a progress bar draws in the ink of its tone over the fill and in the text color over the empty track, each cut at the edge of the fill, so it reads on both.
TEST_F(LayoutTest, DrawsTheLabelOfAProgressBarInTwoColorsAtTheEdgeOfItsFill) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "progress", "id": "bar", "width": 600, "value": 0.5, "tone": "success", "text": "Health 50"}]})");
    frames(2);
    const Theme& theme = getUi().getTheme();
    const DrawListPlayer::Drawn drawn = inspect(getUi());
    std::vector<math::Color> colors;
    for (const DrawListPlayer::DrawnText& text : drawn.texts) {
        if (text.content == "Health 50") {
            colors.push_back(text.style.color);
        }
    }

    ASSERT_EQ(colors.size(), 2U);
    EXPECT_EQ(colors[0], theme.getColor(Theme::Color::OnSuccess));
    EXPECT_EQ(colors[1], theme.getColor(Theme::Color::Text));
    const math::Rect2D bar = getBounds(*gui, "bar");
    EXPECT_TRUE(hasClip(getUi(), math::Rect2D::fromMinMax(bar.getMin(), {bar.getCenter().x, bar.getBottom()})));
    EXPECT_TRUE(hasClip(getUi(), math::Rect2D::fromMinMax({bar.getCenter().x, bar.y}, bar.getMax())));
}

// A slider shows a value that rounds to zero without a sign, and a number field draws its minus and plus as strokes of one weight rather than the hyphen of a font.
TEST_F(LayoutTest, ShowsNumbersWithoutANegativeZeroAndDrawsTheSignsOfNumberFields) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [
        {"kind": "slider", "width": 400, "value": -0.001, "min": -1, "max": 1, "showValue": true},
        {"kind": "numberField", "id": "count", "value": 3}
    ]})");
    // clang-format on
    frames(2);
    const DrawListPlayer::Drawn drawn = inspect(getUi());
    std::vector<std::string> texts;
    for (const DrawListPlayer::DrawnText& text : drawn.texts) {
        texts.emplace_back(text.content);
    }

    EXPECT_NE(std::ranges::find(texts, "0.00"), texts.end());
    EXPECT_EQ(std::ranges::find(texts, "-0.00"), texts.end());
    EXPECT_EQ(std::ranges::find(texts, "-"), texts.end());
    EXPECT_EQ(std::ranges::find(texts, "+"), texts.end());

    const math::Rect2D field = getBounds(*gui, "count");
    const math::Color ink = getUi().getTheme().getColor(Theme::Color::Text);
    int strokes = 0;
    for (const graphics2d::Shape2D& shape : drawn.shapes) {
        strokes += shape.color == ink && field.contains(shape.bounds.getCenter()) ? 1 : 0;
    }

    EXPECT_EQ(strokes, 3);
}

} // namespace haylen::ui
