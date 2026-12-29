#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/math/Easing.hpp"
#include "haylen/math/EasingCurve.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/NavigationStack.hpp"
#include "haylen/ui/NavigationTransition.hpp"
#include "haylen/ui/layout/LayoutStats.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "support/RecordingScreen.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class MotionTest : public ::testing::Test, public test::UiFixture {
  protected:
    // A linear transition of a fifth of a second, which moves a twelfth of its way in each frame of the fixture.
    static constexpr std::string_view kLinear = R"("transition": {"duration": 0.2, "ease": [0, 0, 1, 1]})";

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

// A press that moves the button while its hover still fades it lets the fade end in its own time.
TEST_F(MotionTest, EndsAMotionInItsTimeWhenAnotherPropertyChanges) {
    auto gui = mountButton(std::string(kLinear) + R"(, "hovered": {"opacity": 0.4}, "pressed": {"transform": {"translateX": 30}})");
    frames(2);
    const math::Vec2 center = getBounds(*gui, "play").getCenter();
    pointer(platform::Event::Type::MouseMove, center);
    frames(7);
    const float halfway = getOpacity(*gui, "play");
    ASSERT_GT(halfway, 0.6F);
    ASSERT_LT(halfway, 0.8F);

    pointer(platform::Event::Type::MouseDown, center);
    frames(7);
    EXPECT_FLOAT_EQ(getOpacity(*gui, "play"), 0.4F);
    EXPECT_GT(getTranslateX(*gui, "play"), 10.0F);
    EXPECT_LT(getTranslateX(*gui, "play"), 29.0F);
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

// A spring of a small mass and one that its damping holds back strongly come to their target like any other.
TEST_F(MotionTest, BringsSpringsOfAnyValuesToTheirTarget) {
    for (const std::string_view spring : {R"("transition": {"spring": {"stiffness": 300, "damping": 30, "mass": 0.05}})", R"("transition": {"spring": {"stiffness": 400000, "damping": 40}})", R"("transition": {"spring": {"stiffness": 100, "damping": 20}})"}) {
        auto gui = mount(R"({"kind": "column", "padding": 200, "children": [{"kind": "label", "id": "box", "text": "Box", "style": {)" + std::string(spring) + "}}]}");
        frames(2);
        gui->setStyle("box", core::Json::parse(R"({"transform": {"translateX": 100}, )" + std::string(spring) + "}"));
        frames(kSettleFrames * 3);
        EXPECT_FLOAT_EQ(getTranslateX(*gui, "box"), 100.0F) << spring;
        EXPECT_EQ(gui->getMotionCount(), 0U) << spring;
    }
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

// Every transition of a node that somebody listens to tells its end once: finished, broken off by another target, or at once where reduced motion leaves it out. A transition that goes on to its target through another change of the style never ends in between.
TEST_F(MotionTest, TellsTheEndOfEveryTransition) {
    auto gui = mountButton(R"("transition": {"duration": 0.2, "ease": [0, 0, 1, 1], "properties": ["opacity", "transform"]}, "pressed": {"opacity": 0.5}, "hovered": {"transform": {"scale": 1.2}})");
    gui->listen("play", Component::Notice::TransitionEnd, true);
    frames(2);
    const math::Vec2 center = getBounds(*gui, "play").getCenter();
    // clang-format off
    const auto getEnds = [this] {
        std::vector<std::string> ends;
        for (const test::RecordedEvent& event : getEvents()) {
            if (event.name == "transitionEnd") {
                ends.push_back(event.value.at("property").get<std::string>() + (event.value.at("cancelled").get<bool>() ? ":cancelled" : ":finished"));
            }
        }

        return ends;
    };
    // clang-format on

    // The press changes the opacity while the scale of the hover still moves on to its target.
    pointer(platform::Event::Type::MouseMove, center);
    frames(4);
    pointer(platform::Event::Type::MouseDown, center);
    frames(4);
    EXPECT_EQ(getEnds(), std::vector<std::string>{});
    pointer(platform::Event::Type::MouseUp, center);
    frames(2);
    EXPECT_EQ(getEnds(), std::vector<std::string>{"opacity:cancelled"});
    frames(kSettleFrames);
    EXPECT_EQ(getEnds(), (std::vector<std::string>{"opacity:cancelled", "transform:finished", "opacity:finished"}));

    clearEvents();
    getFixture().device().setAccessibilitySettings({.reducedMotion = true});
    frames(2);
    pointer(platform::Event::Type::MouseMove, {20.0F, 20.0F});
    frames(3);
    EXPECT_EQ(getEnds(), std::vector<std::string>{"transform:finished"});
}

// A node that leaves its GUI tells the end of the motion that it disappears with as its last event, and a sibling the end of its slide to its new place.
TEST_F(MotionTest, TellsTheEndOfADisappearanceAndOfASlide) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "id": "list", "padding": 200, "animateLayout": true, "children": [
        {"kind": "label", "id": "leave", "text": "Leaving", "style": {)" + std::string(kLinear) + R"(, "disappear": {"opacity": 0}}},
        {"kind": "label", "id": "stay", "text": "Stay"}
    ]})");
    // clang-format on
    gui->listen("leave", Component::Notice::TransitionEnd, true);
    frames(2);
    gui->replaceChildren("list", core::Json::parse(R"([{"kind": "label", "id": "stay", "text": "Stay"}])"));
    gui->listen("stay", Component::Notice::TransitionEnd, true);
    EXPECT_TRUE(gui->getDisappearing().contains("leave"));
    frames(3);
    EXPECT_EQ(countEvents("leave:transitionEnd"), 0U);

    frames(kSettleFrames);
    EXPECT_FALSE(gui->getDisappearing().contains("leave"));
    ASSERT_EQ(countEvents("leave:transitionEnd"), 1U);
    ASSERT_EQ(countEvents("stay:transitionEnd"), 1U);
    for (const test::RecordedEvent& event : getEvents()) {
        const core::Json expected{{"property", event.id == "leave" ? "opacity" : "layout"}, {"part", ""}, {"cancelled", false}};
        EXPECT_EQ(event.value, expected) << event.id;
    }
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

// The frame that builds a GUI takes long, and its nodes still appear from their look to appear from.
TEST_F(MotionTest, AppearsFromTheStartAfterAFrameThatTookLong) {
    auto gui = mountButton(std::string(kLinear) + R"(, "appear": {"opacity": 0})");
    getFixture().frames(1, 0.1);
    EXPECT_FLOAT_EQ(getOpacity(*gui, "play"), 0.0F);
    frames(1);
    EXPECT_GT(getOpacity(*gui, "play"), 0.0F);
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

// A filter that keeps some items of a list slides the items it keeps back to their new places from where they drew, with one layout, while the items it drops play their look to disappear to.
TEST_F(MotionTest, SlidesTheItemsThatAFilterKeepsWhileTheOthersLeave) {
    const std::string leaving = R"(, "style": {)" + std::string(kLinear) + R"(, "disappear": {"opacity": 0}}})";
    // clang-format off
    auto gui = mount(R"({"kind": "column", "id": "list", "padding": 200, "gap": 0, "animateLayout": true, "children": [
        {"kind": "label", "id": "apple", "text": "Apple", "height": 40},
        {"kind": "label", "id": "banana", "text": "Banana", "height": 40)" + leaving + R"(,
        {"kind": "label", "id": "cherry", "text": "Cherry", "height": 40)" + leaving + R"(,
        {"kind": "label", "id": "date", "text": "Date", "height": 40}
    ]})");
    // clang-format on
    frames(2);
    const float before = findDrawnText(getUi(), "Date").origin.y;
    // clang-format off
    gui->replaceChildren("list", core::Json::parse(R"([
        {"kind": "label", "id": "apple", "text": "Apple", "height": 40},
        {"kind": "label", "id": "date", "text": "Date", "height": 40}
    ])"));
    // clang-format on
    frames(1);
    EXPECT_NEAR(getComponent(*gui, "date").getLayoutBounds().y, getComponent(*gui, "apple").getLayoutBounds().getBottom(), 0.5F);
    EXPECT_NEAR(findDrawnText(getUi(), "Date").origin.y, before, 1.0F);
    EXPECT_TRUE(hasText("Banana"));
    EXPECT_TRUE(hasText("Cherry"));

    frames(3);
    EXPECT_EQ(getStats().arranges, 0U);
    const float moving = findDrawnText(getUi(), "Date").origin.y;
    EXPECT_LT(moving, before - 1.0F);
    EXPECT_GT(moving, before - 79.0F);

    frames(kSettleFrames);
    EXPECT_NEAR(findDrawnText(getUi(), "Date").origin.y, before - 80.0F, 1.0F);
    EXPECT_FALSE(hasText("Banana"));
    EXPECT_FALSE(hasText("Cherry"));
    EXPECT_EQ(gui->getMotionCount(), 0U);
}

// A node that leaves gives up the focus at once and takes no press while it plays its look to disappear to, so a press on the place it leaves reaches nothing of it.
TEST_F(MotionTest, KeepsANodeThatLeavesInertAndWithoutFocus) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "id": "list", "padding": 200, "children": [
        {"kind": "button", "id": "stay", "text": "Stay"},
        {"kind": "button", "id": "leave", "text": "Leave", "style": {)" + std::string(kLinear) + R"(, "disappear": {"opacity": 0}}}
    ]})");
    // clang-format on
    frames(2);
    gui->command(getUi().getContext(), "leave", "focus", core::Json::object());
    frames(2);
    ASSERT_TRUE(isFocused(*gui, "leave"));
    const math::Vec2 place = getBounds(*gui, "leave").getCenter();

    gui->replaceChildren("list", core::Json::parse(R"([{"kind": "button", "id": "stay", "text": "Stay"}])"));
    frames(2);
    ASSERT_TRUE(hasText("Leave"));
    EXPECT_NE(getUi().getFocus().getFocusedName(), "leave");

    clearEvents();
    click(place);
    frames(1);
    ASSERT_TRUE(hasText("Leave"));
    EXPECT_EQ(countEvents("leave:click"), 0U);

    frames(kSettleFrames);
    EXPECT_FALSE(hasText("Leave"));
}

// A push between two screens whose nodes share a transition id flies the node of the screen that comes from the place of the node of the screen that leaves, which turns transparent for the flight. The flight draws above the screens, so it shows whole from the start of a cross fade that fades its screen in.
TEST_F(MotionTest, FliesASharedElementAcrossAPushOfAStack) {
    auto window = mount(R"({"kind": "column", "id": "area", "width": 800, "height": 600, "align": "stretch"})");
    std::vector<std::string> log;
    const auto grid = std::make_shared<test::RecordingScreen>(getUi(), "grid", log, R"({"kind": "column", "padding": 20, "children": [{"kind": "label", "id": "thumb", "text": "Thumb", "transitionId": "hero"}]})");
    const auto detail = std::make_shared<test::RecordingScreen>(getUi(), "detail", log, R"({"kind": "column", "padding": 300, "children": [{"kind": "label", "id": "photo", "text": "Photo", "transitionId": "hero"}]})");
    const std::shared_ptr<NavigationStack> stack = getUi().getNavigation().createStack({.region = {.gui = window, .node = "area"}, .root = grid});
    frames(3);
    const math::Vec2 thumb = findDrawnText(getUi(), "Thumb").origin;
    const float opaque = findDrawnText(getUi(), "Thumb").style.color.a;

    stack->push(detail, {.effect = std::string(NavigationTransition::kFade), .duration = 1.0F});
    bool flying = false;
    for (int step = 0; step < 10 && !flying; ++step) {
        frames(1);
        const bool thumbHidden = !hasText("Thumb") || findDrawnText(getUi(), "Thumb").style.color.a == 0.0F;
        flying = stack->isTransitioning() && thumbHidden && hasText("Photo");
    }

    ASSERT_TRUE(flying);
    const DrawListPlayer::DrawnText early = findDrawnText(getUi(), "Photo");
    EXPECT_FLOAT_EQ(early.style.color.a, opaque);
    frames(kSettleFrames + 2);
    ASSERT_FALSE(stack->isTransitioning());
    const math::Vec2 own = findDrawnText(getUi(), "Photo").origin;
    EXPECT_LT(math::Vec2::distance(early.origin, thumb), math::Vec2::distance(own, thumb) * 0.4F);
    EXPECT_GT(math::Vec2::distance(own, thumb), 200.0F);
    EXPECT_EQ(detail->getGui()->getMotionCount(), 0U);
}

// The shared element of a push with a slide flies in a straight line from where its source drew as the push started to the place it takes once its screen rests, while both screens slide beneath it, and it draws above every node of both screens.
TEST_F(MotionTest, FliesASharedElementInAnOverlayAboveBothScreens) {
    auto window = mount(R"({"kind": "column", "id": "area", "width": 800, "height": 600, "align": "stretch"})");
    std::vector<std::string> log;
    const auto grid = std::make_shared<test::RecordingScreen>(getUi(), "grid", log, R"({"kind": "column", "padding": 20, "children": [{"kind": "label", "id": "thumb", "text": "Thumb", "width": 120, "height": 40, "transitionId": "hero"}, {"kind": "label", "text": "Grid"}]})");
    const auto detail = std::make_shared<test::RecordingScreen>(getUi(), "detail", log, R"({"kind": "column", "padding": 300, "children": [{"kind": "label", "id": "photo", "text": "Photo", "width": 120, "height": 40, "transitionId": "hero"}, {"kind": "label", "text": "Caption"}]})");
    const std::shared_ptr<NavigationStack> stack = getUi().getNavigation().createStack({.region = {.gui = window, .node = "area"}, .root = grid});
    frames(3);
    const math::Vec2 thumb = findDrawnText(getUi(), "Thumb").origin;

    stack->push(detail, {.effect = std::string(NavigationTransition::kSlide), .duration = 0.5F, .ease = math::EasingCurve(math::Easing::Type::Linear)});
    std::vector<math::Vec2> path;
    for (int step = 0; step < kSettleFrames && stack->isTransitioning(); ++step) {
        frames(1);
        const DrawListPlayer::Drawn drawn = inspect(getUi());
        const bool thumbHidden = !hasText("Thumb") || findDrawnText(getUi(), "Thumb").style.color.a == 0.0F;
        if (!stack->isTransitioning() || !thumbHidden) {
            continue;
        }

        ASSERT_EQ(drawn.texts.back().content, "Photo");
        path.push_back(drawn.texts.back().origin);
    }

    ASSERT_FALSE(stack->isTransitioning());
    ASSERT_GE(path.size(), 10U);
    const math::Vec2 own = findDrawnText(getUi(), "Photo").origin;
    const math::Vec2 way = own - thumb;
    for (const math::Vec2 point : path) {
        const math::Vec2 along = point - thumb;
        const float off = std::fabs(along.x * way.y - along.y * way.x) / way.getLength();
        EXPECT_LT(off, 1.0F);
    }
}

// Reduced motion ends a decorative transition at once, and blends an essential one briefly while its geometry changes at once.
TEST_F(MotionTest, FollowsReducedMotion) {
    getFixture().device().setAccessibilitySettings({.reducedMotion = true});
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
    const math::Rect2D source = photo.getBounds().translated({0.0F, 100.0F});
    const math::Rect2D area = gui->getRoot().getBounds();
    gui->shareFrom(photo, source, area, 0.0F);
    frames(1);
    EXPECT_NEAR(findDrawnText(getUi(), "Photo").origin.y, own.y + 100.0F, 1.0F);

    gui->shareFrom(photo, source, area, 1.0F);
    frames(1);
    EXPECT_NEAR(findDrawnText(getUi(), "Photo").origin.y, own.y, 1.0F);

    gui->setSharedHidden(photo, false);
    frames(1);
    EXPECT_EQ(gui->getMotionCount(), 0U);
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
