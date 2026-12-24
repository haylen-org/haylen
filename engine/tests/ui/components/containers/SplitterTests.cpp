#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Theme.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class SplitterTest : public ::testing::Test, public test::UiFixture {
  protected:
    // A splitter 420 units wide with three panes, whose two handles leave 400 units to the panes, and the properties that the test gives it.
    std::shared_ptr<Gui> mountPanes(const std::string& properties, const std::string& middle = R"({"kind": "spacer", "id": "b"})") {
        // clang-format off
        return mount(R"({"kind": "column", "children": [{"kind": "splitter", "id": "split", "width": 420, "height": 100, )" + properties + R"("children": [
            {"kind": "spacer", "id": "a"}, )" + middle + R"(, {"kind": "spacer", "id": "c"}
        ]}]})");
        // clang-format on
    }

    // The middle of the gutter after a pane, where the handle after it lies.
    [[nodiscard]] math::Vec2 getHandleAfter(const Gui& gui, std::string_view pane) {
        const math::Rect2D& bounds = getBounds(gui, pane);
        return {bounds.getRight() + getMetric(Theme::Metric::SplitterSize) * 0.5F, bounds.getCenter().y};
    }

    [[nodiscard]] float getWidth(const Gui& gui, std::string_view pane) const {
        return getBounds(gui, pane).width;
    }
};

// Each pane takes its weight of the room that the handles leave, from the start of the reading direction.
TEST_F(SplitterTest, SharesTheRoomByTheWeightsOfThePanes) {
    auto gui = mountPanes(R"("sizes": [1, 2, 1], )");
    frames(2);
    EXPECT_EQ(getBounds(*gui, "a"), (math::Rect2D{0.0F, 0.0F, 100.0F, 100.0F}));
    EXPECT_EQ(getBounds(*gui, "b"), (math::Rect2D{110.0F, 0.0F, 200.0F, 100.0F}));
    EXPECT_EQ(getBounds(*gui, "c"), (math::Rect2D{320.0F, 0.0F, 100.0F, 100.0F}));

    gui->set("split", {{"direction", "rightToLeft"}});
    frames(2);
    EXPECT_EQ(getBounds(*gui, "a"), (math::Rect2D{320.0F, 0.0F, 100.0F, 100.0F}));
    EXPECT_EQ(getBounds(*gui, "c"), (math::Rect2D{0.0F, 0.0F, 100.0F, 100.0F}));

    gui->set("split", {{"axis", "vertical"}, {"direction", "inherit"}, {"height", 320}});
    frames(2);
    EXPECT_EQ(getBounds(*gui, "b"), (math::Rect2D{0.0F, 85.0F, 420.0F, 150.0F}));
}

// A pane keeps the minimum size of the splitter or of its own node, the others share what is left, and a room too small for the minimums shrinks the panes by them alike.
TEST_F(SplitterTest, KeepsEveryPaneAtItsMinimumSize) {
    auto gui = mountPanes(R"("sizes": [0.1, 0.8, 0.1], "minSizes": [150], )");
    gui->set("c", {{"minWidth", 60}});
    frames(2);
    EXPECT_EQ(getWidth(*gui, "a"), 150.0F);
    EXPECT_EQ(getWidth(*gui, "b"), 190.0F);
    EXPECT_EQ(getWidth(*gui, "c"), 60.0F);

    gui->set("split", {{"width", 200}});
    frames(2);
    EXPECT_EQ(getWidth(*gui, "a"), 129.0F);
    EXPECT_EQ(getWidth(*gui, "b"), 0.0F);
    EXPECT_EQ(getWidth(*gui, "c"), 51.0F);
}

// A handle moves only the two panes beside it, and its release reports the shares the person chose.
TEST_F(SplitterTest, DragsAHandleWithTheMouseAndReportsTheSizes) {
    auto gui = mountPanes("");
    frames(2);
    ASSERT_EQ(getWidth(*gui, "b"), 133.0F);
    const math::Vec2 handle = getHandleAfter(*gui, "b");
    drag(handle, handle - math::Vec2{50.0F, 0.0F});
    frames();
    EXPECT_EQ(getWidth(*gui, "a"), 133.0F);
    EXPECT_EQ(getWidth(*gui, "b"), 83.0F);
    EXPECT_EQ(getWidth(*gui, "c"), 184.0F);

    const core::Json& sizes = findLastEvent("resize").value.at("sizes");
    ASSERT_EQ(sizes.size(), 3U);
    EXPECT_NEAR(sizes.at(0).get<double>(), 133.0 / 400.0, 1e-6);
    EXPECT_NEAR(sizes.at(1).get<double>(), 83.0 / 400.0, 1e-6);
    EXPECT_NEAR(sizes.at(2).get<double>(), 184.0 / 400.0, 1e-6);
    EXPECT_EQ(gui->getProperties("split")->at("sizes").size(), 3U);
}

TEST_F(SplitterTest, StopsAHandleAtTheMinimumSizesOfItsPanes) {
    auto gui = mountPanes(R"("minSizes": [0, 100, 0], )");
    frames(2);
    const math::Vec2 handle = getHandleAfter(*gui, "b");
    drag(handle, handle - math::Vec2{200.0F, 0.0F});
    frames();
    EXPECT_EQ(getWidth(*gui, "b"), 100.0F);
    EXPECT_EQ(getWidth(*gui, "c"), 167.0F);
}

// On a desktop the handle takes the pointer only over the gap between the panes, so a press beside it reaches the pane.
TEST_F(SplitterTest, LeavesAPressBesideTheGapToThePaneOnADesktop) {
    auto gui = mountPanes("", R"({"kind": "button", "id": "b", "text": "Middle"})");
    frames(2);
    const math::Vec2 press = getHandleAfter(*gui, "a") + math::Vec2{getMetric(Theme::Metric::ControlHeight) * 0.3F, 0.0F};
    ASSERT_TRUE(getBounds(*gui, "b").contains(press));
    click(press);
    EXPECT_EQ(findLastEvent("click").id, "b");
    EXPECT_EQ(getWidth(*gui, "a"), 133.0F);
}

// The focus reaches the first handle from the control above, the arrows along the axis move the handle with the focus by a twentieth of the room, and an arrow across the axis gives the focus to the next handle.
TEST_F(SplitterTest, MovesTheHandlesWithTheArrows) {
    getFixture().device().setPointerDevice(false);
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "button", "id": "before", "text": "Before"}, {"kind": "splitter", "id": "split", "width": 420, "height": 100, "children": [
        {"kind": "spacer", "id": "a"}, {"kind": "spacer", "id": "b"}, {"kind": "spacer", "id": "c"}
    ]}]})");
    // clang-format on
    gui->command(getUi().getContext(), "before", "focus", core::Json::object());
    frames(2);
    key(input::Key::Down);
    key(input::Key::Right);
    frames();
    EXPECT_EQ(getWidth(*gui, "a"), 153.0F);
    EXPECT_EQ(getWidth(*gui, "b"), 113.0F);
    EXPECT_NEAR(findLastEvent("resize").value.at("sizes").at(0).get<double>(), 153.0 / 400.0, 1e-6);

    key(input::Key::Down);
    key(input::Key::Left);
    frames();
    EXPECT_EQ(getWidth(*gui, "a"), 153.0F);
    EXPECT_EQ(getWidth(*gui, "b"), 93.0F);
    EXPECT_EQ(getWidth(*gui, "c"), 154.0F);
}

// A splitter that appears with `autofocus` and the command `focus` give the focus to the first handle, wherever it was among the handles before.
TEST_F(SplitterTest, GivesTheFocusToItsFirstHandle) {
    getFixture().device().setPointerDevice(false);
    auto gui = mountPanes(R"("autofocus": true, )");
    frames(2);
    key(input::Key::Right);
    frames();
    EXPECT_EQ(getWidth(*gui, "a"), 153.0F);

    key(input::Key::Down);
    gui->command(getUi().getContext(), "split", "focus", core::Json::object());
    frames(2);
    key(input::Key::Left);
    frames();
    EXPECT_EQ(getWidth(*gui, "a"), 133.0F);
    EXPECT_EQ(getWidth(*gui, "c"), 134.0F);
}

// A pane cuts what reaches past its share, so a button wider than its pane neither draws over the next pane nor takes the presses there.
TEST_F(SplitterTest, CutsEveryPaneAtItsEdges) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "splitter", "id": "split", "width": 410, "height": 100, "children": [
        {"kind": "row", "id": "a", "children": [{"kind": "button", "id": "wide", "text": "Wide", "width": 300}]},
        {"kind": "button", "id": "next", "text": "Next"}
    ]}]})");
    // clang-format on
    frames(2);
    EXPECT_TRUE(hasClip(getUi(), getBounds(*gui, "a")));
    const math::Rect2D& wide = getBounds(*gui, "wide");
    const math::Rect2D& next = getBounds(*gui, "next");
    ASSERT_GT(wide.getRight(), next.x + 20.0F);
    click({next.x + 20.0F, wide.getCenter().y});
    EXPECT_EQ(findLastEvent("click").id, "next");
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"next:focus", "next:click"}));
}

// A finger on a handle inside a scroll area that moves along the same axis drags the handle, and the area keeps its place.
TEST_F(SplitterTest, KeepsAFingerOnAHandleFromTheScrollAroundIt) {
    // clang-format off
    auto gui = mount(R"({"kind": "scroll", "id": "page", "width": 400, "height": 300, "children": [{"kind": "column", "gap": 0, "children": [
        {"kind": "splitter", "id": "split", "axis": "vertical", "height": 410, "children": [{"kind": "spacer", "id": "a"}, {"kind": "spacer", "id": "b"}]},
        {"kind": "spacer", "height": 600}
    ]}]})");
    // clang-format on
    frames(2);
    const float top = getBounds(*gui, "split").y;
    const math::Rect2D& first = getBounds(*gui, "a");
    ASSERT_EQ(first.height, 200.0F);
    const math::Vec2 handle{first.getCenter().x, first.getBottom() + getMetric(Theme::Metric::SplitterSize) * 0.5F};
    swipe(handle, handle - math::Vec2{0.0F, 80.0F});
    EXPECT_EQ(getBounds(*gui, "split").y, top);
    EXPECT_EQ(getBounds(*gui, "a").height, 120.0F);
    EXPECT_EQ(findLastEvent("resize").id, "split");
}

// The splitter tells the app in the frame its width crosses the collapse width, and its panes change in the next frame, once the app heard it, so the navigation of the app moves its screens in the frame the panes change.
TEST_F(SplitterTest, CollapsesToItsFirstPaneOnceTheAppHeardIt) {
    auto gui = mountPanes(R"("collapse": 500, )");
    EXPECT_TRUE(getEventNames().empty());
    EXPECT_EQ(getWidth(*gui, "a"), 133.0F);

    frames();
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"split:collapse"}));
    EXPECT_TRUE(getLastEvent().value.at("collapsed").get<bool>());
    EXPECT_EQ(getBounds(*gui, "a"), getBounds(*gui, "split"));
    const std::uint64_t hidden = getComponent(*gui, "b").getDrawnFrame();
    frames(2);
    EXPECT_EQ(getComponent(*gui, "b").getDrawnFrame(), hidden);

    clearEvents();
    gui->set("split", {{"width", 620}});
    frames();
    EXPECT_TRUE(getEventNames().empty());
    EXPECT_EQ(getWidth(*gui, "a"), 620.0F);
    frames();
    EXPECT_FALSE(getLastEvent().value.at("collapsed").get<bool>());
    EXPECT_EQ(getWidth(*gui, "a"), 200.0F);
    EXPECT_GT(getComponent(*gui, "b").getDrawnFrame(), hidden);
}

// The shares that a drag reports place the panes again as they were, also once the person closed one, so an app keeps them for its next start.
TEST_F(SplitterTest, TakesBackTheSharesOfAPaneThatThePersonClosed) {
    auto gui = mountPanes("");
    frames(2);
    const math::Vec2 handle = getHandleAfter(*gui, "a");
    drag(handle, handle - math::Vec2{200.0F, 0.0F});
    frames();
    ASSERT_EQ(getWidth(*gui, "a"), 0.0F);

    const core::Json sizes = findLastEvent("resize").value.at("sizes");
    gui->set("split", {{"sizes", {1, 1, 1}}});
    frames();
    ASSERT_EQ(getWidth(*gui, "a"), 133.0F);
    gui->set("split", {{"sizes", sizes}});
    frames();
    EXPECT_EQ(getWidth(*gui, "a"), 0.0F);
}

// A room under the minimum sizes of the panes gives a handle nothing to move.
TEST_F(SplitterTest, KeepsThePanesInARoomUnderTheirMinimumSizes) {
    auto gui = mountPanes(R"("minSizes": [500, 100, 0], )");
    frames(2);
    const math::Vec2 handle = getHandleAfter(*gui, "a");
    const float width = getWidth(*gui, "a");
    drag(handle, handle + math::Vec2{50.0F, 0.0F});
    frames(2);
    EXPECT_EQ(getWidth(*gui, "a"), width);
    EXPECT_EQ(std::ranges::count(getEventNames(), "split:resize"), 0);
}

TEST_F(SplitterTest, RefusesNegativeShares) {
    auto gui = mountPanes("");
    try {
        gui->set("split", {{"sizes", {1, -1}}});
        FAIL() << "A negative share is refused.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The property \"sizes\" of a \"splitter\" must be a list of numbers that are not negative, the share of each pane.");
    }
}

} // namespace haylen::ui
