#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/core/Json.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/layout/LayoutStats.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class MotionTest : public ::testing::Test, public test::UiFixture {
  protected:
    // A linear transition of a fifth of a second, which moves a twelfth of its way in each frame of the fixture.
    static constexpr std::string_view kLinear = R"("transition": {"duration": 0.2, "easing": [0, 0, 1, 1]})";

    // Mounts a button whose own style the test gives, away from the corner the pointer rests in.
    std::shared_ptr<Gui> mountButton(std::string_view style) {
        return mount(R"({"kind": "column", "padding": 200, "children": [{"kind": "button", "id": "play", "text": "Play", "style": {)" + std::string(style) + "}}]}");
    }

    [[nodiscard]] float getOpacity(const Gui& gui, std::string_view id) {
        return getComponent(gui, id).getStyle().getNode().opacity;
    }

    [[nodiscard]] float getTranslateX(const Gui& gui, std::string_view id) {
        return getComponent(gui, id).getStyle().getNode().translate.x;
    }

    // Whether the last frame drew the text.
    [[nodiscard]] bool hasText(std::string_view content) {
        const DrawListPlayer::Drawn drawn = inspect(getUi());
        return std::ranges::any_of(drawn.texts, [content](const DrawListPlayer::DrawnText& text) { return text.content == content; });
    }

    // Runs frames and returns what they allocated.
    [[nodiscard]] std::size_t trackFrames(int count) {
        const test::AllocationTracker tracker;
        frames(count);
        return tracker.getTotal();
    }

    [[nodiscard]] const LayoutStats& getStats() {
        return getUi().getContext().getLayoutStats();
    }
};

// A press that ends halfway moves the button back from the look it shows, not from the look of the press, and asks for frames until it rests.
TEST_F(MotionTest, ReturnsFromTheLookOnTheScreenWhenAPressEndsHalfway) {
    auto gui = mountButton(std::string(kLinear) + R"(, "pressed": {"opacity": 0})");
    frames(2);
    const math::Vec2 center = getBounds(*gui, "play").getCenter();
    pointer(platform::Event::Type::MouseMove, center);
    pointer(platform::Event::Type::MouseDown, center);
    frames(7);
    const float halfway = getOpacity(*gui, "play");
    EXPECT_GT(halfway, 0.3F);
    EXPECT_LT(halfway, 0.7F);
    EXPECT_TRUE(getUi().getContext().isFrameRequested());

    pointer(platform::Event::Type::MouseUp, center);
    frames(2);
    const float returning = getOpacity(*gui, "play");
    EXPECT_GT(returning, halfway - 0.2F);
    EXPECT_LT(returning, halfway + 0.2F);

    frames(kSettleFrames);
    EXPECT_FLOAT_EQ(getOpacity(*gui, "play"), 1.0F);
    EXPECT_EQ(gui->getMotionCount(), 0U);
}

// A spring that changes its target keeps the speed it has, so the node first goes on the way it moved before it turns.
TEST_F(MotionTest, KeepsTheSpeedOfASpringWhoseTargetChangesTwice) {
    constexpr std::string_view kSpring = R"("transition": {"spring": {"stiffness": 100, "damping": 10}})";
    auto gui = mount(R"({"kind": "column", "padding": 200, "children": [{"kind": "label", "id": "box", "text": "Box", "style": {)" + std::string(kSpring) + "}}]}");
    frames(2);
    gui->setStyle("box", core::Json::parse(R"({"transform": {"translateX": 100}, )" + std::string(kSpring) + "}"));
    frames(10);
    const float outward = getTranslateX(*gui, "box");
    ASSERT_GT(outward, 10.0F);

    gui->setStyle("box", core::Json::parse(R"({"transform": {"translateX": -100}, )" + std::string(kSpring) + "}"));
    frames(1);
    EXPECT_GT(getTranslateX(*gui, "box"), outward);

    frames(14);
    const float before = getTranslateX(*gui, "box");
    frames(1);
    const float inward = getTranslateX(*gui, "box");
    ASSERT_LT(inward, before);

    gui->setStyle("box", core::Json::parse(R"({"transform": {"translateX": 100}, )" + std::string(kSpring) + "}"));
    frames(1);
    EXPECT_LT(getTranslateX(*gui, "box"), inward);

    frames(kSettleFrames * 3);
    EXPECT_FLOAT_EQ(getTranslateX(*gui, "box"), 100.0F);
}

// A node with a look to disappear to stays on the screen after it left its GUI until it got there.
TEST_F(MotionTest, KeepsADisappearingNodeUntilItsMotionEnds) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "id": "list", "padding": 200, "children": [
        {"kind": "label", "id": "stay", "text": "Stay"},
        {"kind": "label", "id": "leave", "text": "Leaving", "style": {)" + std::string(kLinear) + R"(, "disappear": {"opacity": 0}}}
    ]})");
    // clang-format on
    frames(2);
    gui->replaceChildren("list", core::Json::parse(R"([{"kind": "label", "id": "stay", "text": "Stay"}])"));
    EXPECT_EQ(gui->find("leave"), nullptr);

    frames(2);
    EXPECT_TRUE(hasText("Leaving"));
    EXPECT_EQ(gui->getMotionCount(), 1U);

    frames(kSettleFrames);
    EXPECT_FALSE(hasText("Leaving"));
    EXPECT_EQ(gui->getMotionCount(), 0U);
}

// A node with a look to appear from moves from it to its style the first time it shows.
TEST_F(MotionTest, MovesANewNodeFromItsLookToAppearFrom) {
    auto gui = mountButton(std::string(kLinear) + R"(, "appear": {"opacity": 0})");
    frames(3);
    const float appearing = getOpacity(*gui, "play");
    EXPECT_GT(appearing, 0.0F);
    EXPECT_LT(appearing, 0.5F);

    frames(kSettleFrames);
    EXPECT_FLOAT_EQ(getOpacity(*gui, "play"), 1.0F);
}

// The siblings of a removed item draw at their old places and slide to their new ones through the transforms of their paint, so the layout runs once.
TEST_F(MotionTest, SlidesTheSiblingsOfARemovedItemWithoutASecondLayout) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "id": "list", "padding": 200, "gap": 0, "animateLayout": true, "children": [
        {"kind": "label", "id": "first", "text": "First", "height": 40},
        {"kind": "label", "id": "second", "text": "Second", "height": 40},
        {"kind": "label", "id": "third", "text": "Third", "height": 40}
    ]})");
    // clang-format on
    frames(2);
    const float before = findDrawnText(getUi(), "Third").origin.y;
    // clang-format off
    gui->replaceChildren("list", core::Json::parse(R"([
        {"kind": "label", "id": "first", "text": "First", "height": 40},
        {"kind": "label", "id": "third", "text": "Third", "height": 40}
    ])"));
    // clang-format on
    frames(1);
    EXPECT_NEAR(getComponent(*gui, "third").getLayoutBounds().y, getComponent(*gui, "first").getLayoutBounds().getBottom(), 0.5F);
    EXPECT_NEAR(findDrawnText(getUi(), "Third").origin.y, before, 1.0F);

    frames(1);
    EXPECT_EQ(getStats().arranges, 0U);
    EXPECT_EQ(gui->getMotionCount(), 1U);

    frames(kSettleFrames);
    EXPECT_NEAR(findDrawnText(getUi(), "Third").origin.y, before - 40.0F, 1.0F);
    EXPECT_EQ(gui->getMotionCount(), 0U);
}

// Reduced motion ends a decorative transition at once, and blends an essential one briefly while its geometry changes at once.
TEST_F(MotionTest, FollowsReducedMotion) {
    getFixture().host().setAccessibilitySettings({.reducedMotion = true});
    auto decorative = mountButton(std::string(kLinear) + R"(, "hovered": {"opacity": 0})");
    frames(2);
    pointer(platform::Event::Type::MouseMove, getBounds(*decorative, "play").getCenter());
    frames(2);
    EXPECT_FLOAT_EQ(getOpacity(*decorative, "play"), 0.0F);
    EXPECT_EQ(decorative->getMotionCount(), 0U);

    pointer(platform::Event::Type::MouseMove, {20.0F, 20.0F});
    frames(1);
    auto essential = mountButton(R"("transition": {"duration": 0.5, "motion": "essential"}, "hovered": {"opacity": 0, "transform": {"translateX": 30}})");
    frames(2);
    pointer(platform::Event::Type::MouseMove, getBounds(*essential, "play").getCenter());
    frames(3);
    EXPECT_GT(getOpacity(*essential, "play"), 0.0F);
    EXPECT_FLOAT_EQ(getTranslateX(*essential, "play"), 30.0F);

    frames(12);
    EXPECT_FLOAT_EQ(getOpacity(*essential, "play"), 0.0F);
}

// A shared element draws at the place of its source at the start of its flight and at its own place at the end.
TEST_F(MotionTest, FliesASharedElementFromItsSource) {
    auto gui = mount(R"({"kind": "column", "padding": 200, "children": [{"kind": "label", "id": "photo", "text": "Photo", "transitionId": "photo"}]})");
    frames(2);
    const math::Vec2 own = findDrawnText(getUi(), "Photo").origin;
    Component& photo = getComponent(*gui, "photo");
    const math::Rect source = photo.getBounds().translated({0.0F, 100.0F});
    gui->shareFrom(photo, source, 0.0F);
    frames(1);
    EXPECT_NEAR(findDrawnText(getUi(), "Photo").origin.y, own.y + 100.0F, 1.0F);

    gui->shareFrom(photo, source, 1.0F);
    frames(1);
    EXPECT_NEAR(findDrawnText(getUi(), "Photo").origin.y, own.y, 1.0F);

    gui->setSharedHidden(photo, false);
    frames(1);
    EXPECT_EQ(gui->getMotionCount(), 0U);
}

// A settled GUI with transitions allocates nothing more than a frame without it.
TEST_F(MotionTest, DrawsASettledGuiWithoutAllocating) {
    frames(5);
    const std::size_t empty = trackFrames(10);
    auto gui = mountButton(std::string(kLinear) + R"(, "hovered": {"background": "#2E7D32"})");
    frames(5);
    EXPECT_EQ(trackFrames(10), empty);
}

// A hover moves its transition without allocating after its first frames, once the slots of the GUI warmed up: the first frame starts the motion, and the second draws the node faded as a group, whose image the renderer makes then.
TEST_F(MotionTest, HoversWithATransitionWithoutAllocatingAfterItsFirstFrames) {
    auto gui = mountButton(std::string(kLinear) + R"(, "hovered": {"background": "#2E7D32", "opacity": 0.5})");
    frames(2);
    const math::Vec2 over = getBounds(*gui, "play").getCenter();
    const math::Vec2 away{20.0F, 20.0F};
    for (int cycle = 0; cycle < 2; ++cycle) {
        pointer(platform::Event::Type::MouseMove, over);
        frames(kSettleFrames);
        pointer(platform::Event::Type::MouseMove, away);
        frames(kSettleFrames);
    }

    constexpr int kMoving = 8;
    const std::size_t idle = trackFrames(kMoving);
    pointer(platform::Event::Type::MouseMove, over);
    frames(2);
    EXPECT_EQ(gui->getMotionCount(), 1U);
    EXPECT_EQ(trackFrames(kMoving), idle);
}

// A spring whose target changes while it moves allocates nothing more than still frames.
TEST_F(MotionTest, RetargetsASpringWithoutAllocating) {
    auto gui = mountButton(R"("transition": {"spring": "motion.bouncy"}, "hovered": {"transform": {"translateX": 40}, "background": "#2E7D32"})");
    frames(2);
    const math::Vec2 over = getBounds(*gui, "play").getCenter();
    const math::Vec2 away{20.0F, 20.0F};
    for (int cycle = 0; cycle < 3; ++cycle) {
        pointer(platform::Event::Type::MouseMove, over);
        frames(3);
        pointer(platform::Event::Type::MouseMove, away);
        frames(3);
    }

    frames(kSettleFrames * 3);
    const std::size_t idle = trackFrames(12);
    std::size_t moving = 0;
    for (int cycle = 0; cycle < 2; ++cycle) {
        pointer(platform::Event::Type::MouseMove, over);
        moving += trackFrames(3);
        pointer(platform::Event::Type::MouseMove, away);
        moving += trackFrames(3);
    }

    EXPECT_EQ(moving, idle);
}

} // namespace haylen::ui
