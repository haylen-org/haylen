#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Scaling.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/layout/LayoutStats.hpp"
#include "support/AllocationTracker.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class LayoutEngineTest : public ::testing::Test, public test::UiFixture {
  protected:
    // The counters of the layout of the last frame, which the next frame starts again from zero.
    [[nodiscard]] const LayoutStats& getStats() {
        return getUi().getContext().getLayoutStats();
    }

    // Rows of a fixed size, each with a label, as JSON nodes separated by commas, so every row bounds the layout of its label.
    [[nodiscard]] static std::string rows(int count) {
        std::string list;
        for (int index = 0; index < count; ++index) {
            const std::string number = std::to_string(index);
            list += (index > 0 ? ", " : "") + std::string(R"({"kind": "row", "id": "row)") + number + R"(", "width": 400, "height": 40, "children": [{"kind": "label", "id": "label)" + number + R"(", "text": "Row )" + number + R"("}]})";
        }

        return list;
    }

    // Runs a frame and returns what it allocated.
    [[nodiscard]] std::size_t trackFrame() {
        const test::AllocationTracker tracker;
        frames();
        return tracker.getTotal();
    }

    // The place of a text among the texts the last frame drew, or the count of the texts when the frame drew no such text.
    [[nodiscard]] std::size_t findText(std::string_view content) {
        const Backend& backend = getUi().getBackend();
        const std::span<const Backend::Text> texts = backend.getTexts();
        const auto found = std::ranges::find_if(texts, [&backend, content](const Backend::Text& drawn) { return backend.getContent(drawn) == content; });
        return static_cast<std::size_t>(found - texts.begin());
    }
};

// A frame where nothing changed measures and arranges no node, since every node keeps its layout until something in it changes.
TEST_F(LayoutEngineTest, LaysOutNothingInAFrameWhereNothingChanged) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [
        {"kind": "label", "id": "title", "text": "Settings"},
        {"kind": "button", "text": "Play"},
        {"kind": "row", "children": [{"kind": "checkbox", "text": "Music"}, {"kind": "slider", "value": 0.5, "grow": 1}]},
        {"kind": "textField", "value": "Ana"}
    ]})");
    // clang-format on
    frames(5);
    frames();
    EXPECT_EQ(getStats().measures, 0U);
    EXPECT_EQ(getStats().cacheHits, 0U);
    EXPECT_EQ(getStats().arranges, 0U);
    EXPECT_EQ(getStats().roots.area, 0U);
    EXPECT_EQ(getStats().roots.environment, 0U);
    EXPECT_EQ(getStats().roots.change, 0U);

    // A change of one node lays its part of the tree out again in the next frame.
    gui->set("title", {{"text", "Settings of the whole app"}});
    frames();
    EXPECT_GT(getStats().measures, 0U);
    EXPECT_GT(getStats().arranges, 0U);
}

// A node measured again under constraints it already answered returns the size it kept, until it changes.
TEST_F(LayoutEngineTest, AnswersARepeatedMeasureFromTheCacheOfTheNode) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "label", "id": "title", "text": "Tiny Island"}]})");
    frames(2);
    Component& title = getComponent(*gui, "title");
    getUi().getBackend().makeCurrent();
    LayoutContext layout(getUi().getContext());
    const LayoutStats& stats = layout.getStats();
    const Constraints room = Constraints::forWidth(123.0F);

    const math::Vec2 first = title.measure(layout, room);
    const std::uint32_t measures = stats.measures;
    const std::uint32_t hits = stats.cacheHits;
    const math::Vec2 again = title.measure(layout, room);
    EXPECT_EQ(again, first);
    EXPECT_EQ(stats.measures, measures);
    EXPECT_EQ(stats.cacheHits, hits + 1U);

    // A change of the node forgets the measures it kept.
    gui->set("title", {{"text", "Tiny Island at dusk"}});
    static_cast<void>(title.measure(layout, room));
    EXPECT_EQ(stats.measures, measures + 1U);
}

// A row of a fixed size bounds the layout of what changes inside it, so a label that changes its text lays out only its row, and every other row keeps its place.
TEST_F(LayoutEngineTest, LaysOutOnlyTheRowWhoseLabelChanged) {
    auto gui = mount(R"({"kind": "column", "gap": 0, "children": [)" + rows(50) + "]}");
    frames(5);
    const math::Rect first = getBounds(*gui, "row0");
    const math::Rect before = getBounds(*gui, "row24");
    const math::Rect row = getBounds(*gui, "row25");
    const math::Rect after = getBounds(*gui, "row26");
    const math::Rect last = getBounds(*gui, "row49");
    const float width = getBounds(*gui, "label25").width;

    gui->set("label25", {{"text", "Row 25 with a longer text"}});
    frames();
    const LayoutStats& stats = getStats();
    EXPECT_EQ(stats.roots.change, 1U);
    EXPECT_EQ(stats.roots.area, 0U);
    EXPECT_EQ(stats.roots.environment, 0U);

    // The row and its label arrange again, and only the label measures, at most once for each width the row offers it.
    EXPECT_EQ(stats.arranges, 2U);
    EXPECT_GE(stats.measures, 1U);
    EXPECT_LE(stats.measures, 2U);

    EXPECT_GT(getBounds(*gui, "label25").width, width);
    EXPECT_EQ(getBounds(*gui, "row25"), row);
    EXPECT_EQ(getBounds(*gui, "row0"), first);
    EXPECT_EQ(getBounds(*gui, "row24"), before);
    EXPECT_EQ(getBounds(*gui, "row26"), after);
    EXPECT_EQ(getBounds(*gui, "row49"), last);
}

// The start side of a margin or a padding lies on the left in a left to right UI and on the right in a right to left one, and the end side on the other.
TEST_F(LayoutEngineTest, PlacesTheLogicalSidesByTheDirection) {
    for (const bool rightToLeft : {false, true}) {
        const std::string direction = rightToLeft ? "rightToLeft" : "leftToRight";
        // clang-format off
        auto gui = mount(R"({"kind": "column", "id": "page", "width": 600, "direction": ")" + direction + R"(", "children": [
            {"kind": "column", "id": "box", "width": 300, "padding": {"start": 40, "end": 10}, "children": [{"kind": "spacer", "id": "inner", "height": 20}]},
            {"kind": "spacer", "id": "badge", "width": 50, "height": 20, "align": "start", "margin": {"start": 30}}
        ]})");
        // clang-format on
        frames(2);
        const math::Rect page = getBounds(*gui, "page");
        const math::Rect box = getBounds(*gui, "box");
        const math::Rect inner = getBounds(*gui, "inner");
        const math::Rect badge = getBounds(*gui, "badge");
        if (rightToLeft) {
            EXPECT_EQ(inner.x, box.x + 10.0F) << direction;
            EXPECT_EQ(inner.getRight(), box.getRight() - 40.0F) << direction;
            EXPECT_EQ(badge.getRight(), page.getRight() - 30.0F) << direction;
        } else {
            EXPECT_EQ(inner.x, box.x + 40.0F) << direction;
            EXPECT_EQ(inner.getRight(), box.getRight() - 10.0F) << direction;
            EXPECT_EQ(badge.x, page.x + 30.0F) << direction;
        }

        EXPECT_EQ(badge.width, 50.0F) << direction;
        ASSERT_TRUE(getUi().unmount(*gui));
    }
}

// A row that aligns its children by their baselines lines up the first line of a label with the line of a text field, whose text sits lower in its box.
TEST_F(LayoutEngineTest, LinesUpTheBaselinesOfALabelAndAField) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "row", "alignItems": "baseline", "children": [
        {"kind": "label", "id": "name", "text": "Name"},
        {"kind": "textField", "id": "field", "value": "Ana", "width": 300}
    ]}]})");
    // clang-format on
    frames(2);
    const Component& name = getComponent(*gui, "name");
    const Component& field = getComponent(*gui, "field");
    ASSERT_TRUE(name.getBaseline().has_value());
    ASSERT_TRUE(field.getBaseline().has_value());
    EXPECT_GT(*field.getBaseline(), *name.getBaseline());

    // The tops of the children land on whole units, so their baselines agree within one unit.
    const float nameLine = name.getBounds().y + *name.getBaseline();
    const float fieldLine = field.getBounds().y + *field.getBaseline();
    EXPECT_NEAR(nameLine, fieldLine, 1.0F);
    EXPECT_GT(name.getBounds().y, field.getBounds().y);
}

// An absolute child lies at its inset from the sides of its parent, padding included, where the end side follows the direction, and takes no room from the children of the flow.
TEST_F(LayoutEngineTest, PlacesAnAbsoluteChildAtItsInset) {
    for (const bool rightToLeft : {false, true}) {
        const std::string direction = rightToLeft ? "rightToLeft" : "leftToRight";
        // clang-format off
        auto gui = mount(R"({"kind": "column", "direction": ")" + direction + R"(", "children": [{"kind": "column", "id": "card", "width": 400, "height": 300, "padding": 30, "children": [
            {"kind": "spacer", "id": "flow", "height": 40},
            {"kind": "spacer", "id": "badge", "position": "absolute", "inset": {"top": 10, "end": 20}, "width": 50, "height": 40}
        ]}]})");
        // clang-format on
        frames(2);
        const math::Rect card = getBounds(*gui, "card");
        const float x = rightToLeft ? card.x + 20.0F : card.getRight() - 70.0F;
        EXPECT_EQ(getBounds(*gui, "badge"), (math::Rect{x, card.y + 10.0F, 50.0F, 40.0F})) << direction;
        EXPECT_EQ(getBounds(*gui, "flow").y, card.y + 30.0F) << direction;
        ASSERT_TRUE(getUi().unmount(*gui));
    }
}

// Siblings draw by ascending z-index whatever their order, so a later sibling with a lower z-index draws first.
TEST_F(LayoutEngineTest, DrawsSiblingsInTheOrderOfTheirZIndex) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "column", "width": 400, "height": 200, "children": [
        {"kind": "label", "id": "above", "text": "Above", "position": "absolute", "inset": {"top": 0, "start": 0}, "zIndex": 2},
        {"kind": "label", "id": "below", "text": "Below", "position": "absolute", "inset": {"top": 0, "start": 0}, "zIndex": 1}
    ]}]})");
    // clang-format on
    frames(2);
    const std::size_t above = findText("Above");
    const std::size_t below = findText("Below");
    const std::size_t drawn = getUi().getBackend().getTexts().size();
    ASSERT_LT(above, drawn);
    ASSERT_LT(below, drawn);
    EXPECT_LT(below, above);

    gui->set("below", {{"zIndex", 3}});
    frames();
    EXPECT_LT(findText("Above"), findText("Below"));
}

// The node that draws over the others takes the pointer where they overlap, so a press lands on the sibling with the higher z-index.
TEST_F(LayoutEngineTest, GivesThePointerToTheSiblingWithTheHigherZIndex) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "column", "width": 400, "height": 200, "children": [
        {"kind": "button", "id": "front", "text": "Front", "position": "absolute", "inset": {"top": 0, "start": 0}, "width": 160, "height": 64, "zIndex": 2},
        {"kind": "button", "id": "back", "text": "Back", "position": "absolute", "inset": {"top": 0, "start": 0}, "width": 160, "height": 64, "zIndex": 1}
    ]}]})");
    // clang-format on
    frames(2);
    ASSERT_EQ(getBounds(*gui, "front"), getBounds(*gui, "back"));
    click(*gui, "front");
    EXPECT_EQ(findLastEvent("click").id, "front");

    gui->set("back", {{"zIndex", 3}});
    frames(2);
    clearEvents();
    click(*gui, "back");
    EXPECT_EQ(findLastEvent("click").id, "back");
}

// The layout rounds the edges of the nodes to the pixels of the screen, never their sizes, so neighbors share an edge without a gap at a scale whose units are fractions of a pixel.
TEST_F(LayoutEngineTest, KeepsNeighborsTogetherAtAFractionalScale) {
    getUi().setScaling({.mode = Scaling::Mode::Design, .factor = 1.3F});
    frames(2);
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "row", "align": "start", "gap": 0, "children": [
        {"kind": "spacer", "id": "a", "width": 13, "height": 10},
        {"kind": "spacer", "id": "b", "width": 7, "height": 10},
        {"kind": "spacer", "id": "c", "width": 11, "height": 10},
        {"kind": "spacer", "id": "d", "width": 5, "height": 10},
        {"kind": "spacer", "id": "e", "width": 9, "height": 10}
    ]}]})");
    // clang-format on
    frames(2);
    const math::Vec2 density = getUi().getBackend().getDensity();
    ASSERT_GT(std::fabs(density.x - std::round(density.x)), 0.01F) << "The pixels of a UI unit must be a fraction for the edges to need rounding.";

    const std::array<std::string_view, 5> ids{"a", "b", "c", "d", "e"};
    for (std::size_t index = 0; index < ids.size(); ++index) {
        const math::Rect bounds = getBounds(*gui, ids[index]);
        const float left = bounds.x * density.x;
        const float right = bounds.getRight() * density.x;
        EXPECT_NEAR(left, std::round(left), 1e-3F) << ids[index];
        EXPECT_NEAR(right, std::round(right), 1e-3F) << ids[index];
        if (index + 1 < ids.size()) {
            EXPECT_NEAR(bounds.getRight(), getBounds(*gui, ids[index + 1]).x, 1e-4F) << ids[index];
        }
    }
}

// The relayout of one label in a long list allocates nothing. The change itself stores the new text, so only the frames count, and a frame that lays the row out again allocates exactly what a frame where nothing changed allocates, since the engine allocates a little every frame on its own.
TEST_F(LayoutEngineTest, LaysOutOneLeafOfALongListWithoutAllocating) {
    const std::string original = "Row 100";
    const std::string changed = "Row 100 with a longer text";
    auto gui = mount(R"({"kind": "column", "gap": 0, "children": [)" + rows(200) + "]}");
    frames(5);

    // Both texts of the label lay out before the count, so the text cache holds them and the storage of the frame has room for them.
    for (int cycle = 0; cycle < 3; ++cycle) {
        gui->set("label100", {{"text", changed}});
        frames(2);
        gui->set("label100", {{"text", original}});
        frames(2);
    }

    frames(5);
    std::size_t idle = 0;
    std::size_t relaid = 0;
    for (int cycle = 0; cycle < 4; ++cycle) {
        idle += trackFrame();
        gui->set("label100", {{"text", cycle % 2 == 0 ? changed : original}});
        relaid += trackFrame();
        EXPECT_EQ(getStats().roots.change, 1U);
    }

    EXPECT_EQ(relaid, idle);
}

} // namespace haylen::ui
