#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

#include "haylen/core/Json.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/DisplayList.hpp"
#include "haylen/ui/Gui.hpp"
#include "support/AllocationTracker.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class DisplayListTest : public ::testing::Test, public test::UiFixture {
  protected:
    // The id of the node that a GUI hit tests at a point in design units, or an empty id where every node lets the point through.
    [[nodiscard]] std::string hit(const Gui& gui, math::Vec2 point) {
        const Component* node = gui.hitTest(getUi().getContext().toUi(point));
        return node != nullptr ? node->getId() : std::string();
    }

    // Records a tree of nodes of some depth and breadth into a list, as a GUI draws them.
    static void record(DisplayList& list, int breadth) {
        list.begin();
        list.enter({.rect = {0.0F, 0.0F, 1000.0F, 1000.0F}});
        list.pushClip({0.0F, 0.0F, 800.0F, 800.0F}, std::nullopt);
        for (int index = 0; index < breadth; ++index) {
            const auto offset = static_cast<float>(index) * 10.0F;
            list.enter({.handle = {.index = static_cast<std::uint32_t>(index), .generation = 1}, .rect = {offset, offset, 40.0F, 40.0F}, .coverage = PointerCoverage::Take});
            list.leave();
        }

        list.popClip();
        list.leave();
    }
};

TEST_F(DisplayListTest, HitTestsTheNodeThatDrawsOnTop) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "column", "width": 400, "height": 200, "children": [
        {"kind": "button", "id": "front", "text": "Front", "position": "absolute", "inset": {"top": 0, "start": 0}, "width": 160, "height": 64, "zIndex": 2},
        {"kind": "button", "id": "back", "text": "Back", "position": "absolute", "inset": {"top": 0, "start": 0}, "width": 160, "height": 64, "zIndex": 1}
    ]}]})");
    // clang-format on
    frames(2);
    const math::Vec2 center = getBounds(*gui, "front").getCenter();
    EXPECT_EQ(hit(*gui, center), "front");

    gui->set("back", {{"zIndex", 3}});
    frames();
    EXPECT_EQ(hit(*gui, center), "back");
}

TEST_F(DisplayListTest, LetsThePointerThroughContainersAndNodesThatIgnoreIt) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "id": "page", "width": 600, "height": 400, "children": [
        {"kind": "button", "id": "save", "text": "Save", "width": 160, "height": 64},
        {"kind": "panel", "id": "panel", "width": 300, "height": 200, "children": [{"kind": "label", "id": "note", "text": "Note"}]}
    ]})");
    // clang-format on
    frames(2);
    const math::Vec2 save = getBounds(*gui, "save").getCenter();
    const math::Rect2D page = getBounds(*gui, "page");
    EXPECT_EQ(hit(*gui, save), "save");
    EXPECT_EQ(hit(*gui, getBounds(*gui, "note").getCenter()), "panel");
    EXPECT_EQ(hit(*gui, {page.getRight() - 10.0F, page.getBottom() - 10.0F}), "");

    gui->set("save", {{"pointer", "none"}});
    gui->set("panel", {{"pointer", "none"}});
    frames();
    EXPECT_EQ(hit(*gui, save), "");
    EXPECT_EQ(hit(*gui, getBounds(*gui, "note").getCenter()), "");
}

TEST_F(DisplayListTest, CutsNodesToTheClipsAroundThem) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "column", "id": "box", "width": 300, "height": 100, "overflow": "clip", "children": [
        {"kind": "button", "id": "inside", "text": "Inside", "position": "absolute", "inset": {"top": 0, "start": 0}, "width": 120, "height": 60},
        {"kind": "button", "id": "outside", "text": "Outside", "position": "absolute", "inset": {"top": 140, "start": 0}, "width": 120, "height": 60}
    ]}]})");
    // clang-format on
    frames(2);
    const math::Vec2 outside = getBounds(*gui, "outside").getCenter();
    EXPECT_EQ(hit(*gui, getBounds(*gui, "inside").getCenter()), "inside");
    EXPECT_EQ(hit(*gui, outside), "");

    gui->set("box", {{"overflow", "visible"}});
    frames();
    EXPECT_EQ(hit(*gui, outside), "outside");
}

// A popup that a node in a clipped area opens draws in a pane of its own, which the clip of the area does not cut.
TEST_F(DisplayListTest, CutsOnlyTheNodesOfThePaneOfAClip) {
    DisplayList list;
    list.begin();
    list.pushClip({0.0F, 0.0F, 100.0F, 100.0F}, 1);
    list.enter({.handle = {.index = 1, .generation = 1}, .rect = {0.0F, 0.0F, 300.0F, 300.0F}, .pane = 1, .coverage = PointerCoverage::Take});
    list.leave();
    list.pushClip({0.0F, 0.0F, 300.0F, 300.0F}, 2);
    list.enter({.handle = {.index = 2, .generation = 1}, .rect = {0.0F, 0.0F, 300.0F, 300.0F}, .pane = 2, .coverage = PointerCoverage::Take});
    list.leave();
    list.popClip();
    list.popClip();

    EXPECT_FALSE(list.hitTest({200.0F, 200.0F}, 1));
    EXPECT_EQ(list.hitTest({200.0F, 200.0F}, 2), std::optional<std::size_t>(1));
}

TEST_F(DisplayListTest, FollowsTheContentOfAScrollAsItWasDrawn) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "scroll", "id": "area", "width": 400, "height": 300, "children": [{"kind": "column", "gap": 0, "children": [
        {"kind": "button", "id": "first", "text": "First", "height": 200},
        {"kind": "button", "id": "second", "text": "Second", "height": 200},
        {"kind": "button", "id": "third", "text": "Third", "height": 200},
        {"kind": "button", "id": "fourth", "text": "Fourth", "height": 200}
    ]}]}]})");
    // clang-format on
    frames(2);
    const math::Rect2D area = getBounds(*gui, "area");
    const math::Vec2 point{area.x + 20.0F, area.y + 50.0F};
    EXPECT_EQ(hit(*gui, point), "first");
    EXPECT_EQ(hit(*gui, {point.x, area.getBottom() + 50.0F}), "");

    gui->command(getUi().getContext(), "area", "scrollTo", core::Json{{"offset", 400}, {"animated", false}});
    frames(2);
    EXPECT_EQ(hit(*gui, point), "third");
}

TEST_F(DisplayListTest, ForgetsTheNodesOfAGuiThatStopsDrawing) {
    auto gui = mount(R"({"kind": "button", "id": "save", "text": "Save", "width": 160, "height": 64})");
    frames(2);
    const math::Vec2 center = getBounds(*gui, "save").getCenter();
    EXPECT_EQ(hit(*gui, center), "save");

    gui->setVisible(false);
    frames();
    EXPECT_TRUE(gui->getDisplayList().isEmpty());
    EXPECT_EQ(hit(*gui, center), "");
}

TEST_F(DisplayListTest, RecordsAgainAndHitTestsWithoutAllocating) {
    DisplayList list;
    record(list, 200);
    const test::AllocationTracker tracker;
    for (int round = 0; round < 100; ++round) {
        record(list, 200);
        const std::optional<std::size_t> found = list.hitTest({105.0F, 105.0F});
        ASSERT_TRUE(found.has_value());
        EXPECT_EQ(list.getEntries()[*found].node.index, 10U);
        EXPECT_FALSE(list.hitTest({900.0F, 900.0F}).has_value());
    }

    EXPECT_EQ(tracker.getTotal(), 0U);
}

TEST_F(DisplayListTest, RepeatsTheFramesOfAScrollingGuiAndItsHitTestsWithoutAllocating) {
    // The engine allocates a little every frame on its own, so the frames of a GUI of many nodes must allocate exactly what the frames of a GUI of one node allocate.
    // clang-format off
    const auto measure = [this](const Gui& gui) {
        frames(10);
        const test::AllocationTracker tracker;
        for (int frame = 0; frame < 30; ++frame) {
            frames();
            static_cast<void>(gui.hitTest({100.0F, 100.0F}));
        }

        return tracker.getTotal();
    };
    // clang-format on
    auto plain = mount(R"({"kind": "column", "children": [{"kind": "spacer", "height": 600}]})");
    const std::size_t without = measure(*plain);
    getUi().unmount(*plain);

    auto gui = mount(R"({"kind": "scroll", "id": "area", "width": 400, "height": 300, "children": [{"kind": "column", "gap": 0, "children": [)" + labels(80) + R"(]}]})");
    EXPECT_EQ(measure(*gui), without);
}

} // namespace haylen::ui
