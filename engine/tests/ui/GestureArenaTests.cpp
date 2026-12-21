#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "haylen/math/Vec2.hpp"
#include "haylen/ui/input/GestureArena.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::ui {

class GestureArenaTest : public ::testing::Test {
  protected:
    using Gesture = GestureArena::Gesture;
    using Reason = GestureArena::Reason;
    using Device = PointerEvent::Device;

    static PointerEvent event(PointerEvent::Kind kind, std::uint64_t id, Device device, math::Vec2 position, double time = 0.0) {
        return {.id = id, .kind = kind, .device = device, .position = position, .time = time};
    }

    void open(std::uint64_t id, Device device, std::span<const GestureArena::Member> members, math::Vec2 position = {}) {
        arena.open(event(PointerEvent::Kind::Down, id, device, position), members);
    }

    void move(std::uint64_t id, Device device, math::Vec2 position) {
        arena.move(event(PointerEvent::Kind::Move, id, device, position));
    }

    void lift(std::uint64_t id, Device device, math::Vec2 position = {}) {
        arena.close(event(PointerEvent::Kind::Up, id, device, position));
    }

    // Returns the decision of a pointer since the decisions were last cleared, or nothing while its arena is open.
    [[nodiscard]] std::optional<GestureArena::Decision> findDecision(std::uint64_t id) const {
        for (const GestureArena::Decision& decision : arena.getDecisions()) {
            if (decision.pointer == id) {
                return decision;
            }
        }

        return std::nullopt;
    }

    GestureArena arena;
};

TEST_F(GestureArenaTest, AControlThatClaimsWinsTheFingerAtOnce) {
    const std::array<GestureArena::Member, 2> members{{{.gesture = Gesture::Claim}, {.gesture = Gesture::ScrollVertical}}};
    open(1, Device::Touch, members);

    const std::optional<GestureArena::Decision> decision = findDecision(1);
    ASSERT_TRUE(decision.has_value());
    EXPECT_EQ(decision->winner, std::optional<std::size_t>(0));
    EXPECT_EQ(decision->gesture, Gesture::Claim);
    EXPECT_EQ(decision->reason, Reason::Claimed);
}

TEST_F(GestureArenaTest, AReleaseInsideTheSlopTaps) {
    const std::array<GestureArena::Member, 2> members{{{.gesture = Gesture::Tap}, {.gesture = Gesture::ScrollVertical}}};
    open(1, Device::Touch, members);
    move(1, Device::Touch, {3.0F, 4.0F});
    EXPECT_TRUE(arena.isUndecided(Device::Touch, 1));
    lift(1, Device::Touch, {3.0F, 4.0F});

    const std::optional<GestureArena::Decision> decision = findDecision(1);
    ASSERT_TRUE(decision.has_value());
    EXPECT_EQ(decision->gesture, Gesture::Tap);
    EXPECT_EQ(decision->reason, Reason::Released);
}

TEST_F(GestureArenaTest, ADragThatStartsOnAButtonScrollsTheInnermostAreaAlongItsAxis) {
    const std::array<GestureArena::Member, 3> members{{{.gesture = Gesture::Tap}, {.gesture = Gesture::ScrollHorizontal}, {.gesture = Gesture::ScrollVertical}}};
    open(1, Device::Touch, members);
    move(1, Device::Touch, {2.0F, 8.0F});
    EXPECT_TRUE(arena.isUndecided(Device::Touch, 1));
    move(1, Device::Touch, {3.0F, 20.0F});

    const std::optional<GestureArena::Decision> decision = findDecision(1);
    ASSERT_TRUE(decision.has_value());
    EXPECT_EQ(decision->winner, std::optional<std::size_t>(2));
    EXPECT_EQ(decision->reason, Reason::Slop);
}

TEST_F(GestureArenaTest, TheMouseNeverScrollsAndKeepsItsPressAcrossTheSlop) {
    const std::array<GestureArena::Member, 2> members{{{.gesture = Gesture::Tap}, {.gesture = Gesture::ScrollVertical}}};
    open(0, Device::Mouse, members);
    move(0, Device::Mouse, {0.0F, 60.0F});
    EXPECT_TRUE(arena.isUndecided(Device::Mouse, 0));
    lift(0, Device::Mouse, {0.0F, 2.0F});

    const std::optional<GestureArena::Decision> decision = findDecision(0);
    ASSERT_TRUE(decision.has_value());
    EXPECT_EQ(decision->gesture, Gesture::Tap);
    EXPECT_EQ(decision->reason, Reason::Released);
}

TEST_F(GestureArenaTest, AFingerThatTravelsPastTheSlopPressesNothing) {
    const std::array<GestureArena::Member, 1> members{{{.gesture = Gesture::Tap}}};
    open(1, Device::Touch, members);
    move(1, Device::Touch, {30.0F, 0.0F});

    const std::optional<GestureArena::Decision> decision = findDecision(1);
    ASSERT_TRUE(decision.has_value());
    EXPECT_FALSE(decision->winner.has_value());
    EXPECT_EQ(decision->reason, Reason::Cancelled);
}

TEST_F(GestureArenaTest, ASecondFingerCancelsThePressesOfBothFingers) {
    const std::array<GestureArena::Member, 1> members{{{.gesture = Gesture::Tap}}};
    open(1, Device::Touch, members);
    EXPECT_TRUE(arena.isUndecided(Device::Touch, 1));
    open(2, Device::Touch, members, {200.0F, 0.0F});

    for (const std::uint64_t finger : {1U, 2U}) {
        const std::optional<GestureArena::Decision> decision = findDecision(finger);
        ASSERT_TRUE(decision.has_value());
        EXPECT_FALSE(decision->winner.has_value());
        EXPECT_EQ(decision->reason, Reason::Cancelled);
    }
}

TEST_F(GestureArenaTest, AFingerThatAStickClaimedLeavesTheScreenToTheOthers) {
    const std::array<GestureArena::Member, 1> stick{{{.gesture = Gesture::Claim}}};
    const std::array<GestureArena::Member, 1> button{{{.gesture = Gesture::Tap}}};
    open(1, Device::Touch, stick);
    open(2, Device::Touch, button, {300.0F, 0.0F});
    EXPECT_TRUE(arena.isUndecided(Device::Touch, 2));
    lift(2, Device::Touch, {300.0F, 0.0F});

    const std::optional<GestureArena::Decision> decision = findDecision(2);
    ASSERT_TRUE(decision.has_value());
    EXPECT_EQ(decision->gesture, Gesture::Tap);
    EXPECT_EQ(decision->reason, Reason::Released);
    EXPECT_EQ(arena.getWinner(Device::Touch, 1), std::optional<std::size_t>(0));
}

TEST_F(GestureArenaTest, AFingerThatLandsOnGlidingContentCatchesItAndPressesNothing) {
    const std::array<GestureArena::Member, 2> members{{{.gesture = Gesture::Tap}, {.gesture = Gesture::ScrollVertical, .gliding = true}}};
    open(1, Device::Touch, members);

    const std::optional<GestureArena::Decision> decision = findDecision(1);
    ASSERT_TRUE(decision.has_value());
    EXPECT_EQ(decision->winner, std::optional<std::size_t>(1));
    EXPECT_EQ(decision->reason, Reason::Caught);
}

TEST_F(GestureArenaTest, AFlickThatLiftsPastTheSlopStillGivesTheAreaTheFinger) {
    const std::array<GestureArena::Member, 2> members{{{.gesture = Gesture::Tap}, {.gesture = Gesture::ScrollVertical}}};
    open(1, Device::Touch, members);
    lift(1, Device::Touch, {0.0F, -40.0F});

    const std::optional<GestureArena::Decision> decision = findDecision(1);
    ASSERT_TRUE(decision.has_value());
    EXPECT_EQ(decision->gesture, Gesture::ScrollVertical);
    EXPECT_EQ(decision->reason, Reason::Slop);
}

TEST_F(GestureArenaTest, APointerHeldStillWinsItsLongPress) {
    arena.setLongPressDuration(0.5F);
    const std::array<GestureArena::Member, 2> members{{{.gesture = Gesture::Tap}, {.gesture = Gesture::LongPress}}};
    open(0, Device::Mouse, members);
    EXPECT_TRUE(arena.isWaiting());
    arena.advance(0.3);
    EXPECT_FALSE(findDecision(0).has_value());
    arena.advance(0.6);

    const std::optional<GestureArena::Decision> decision = findDecision(0);
    ASSERT_TRUE(decision.has_value());
    EXPECT_EQ(decision->gesture, Gesture::LongPress);
    EXPECT_EQ(decision->reason, Reason::LongPress);
    EXPECT_FALSE(arena.isWaiting());
}

TEST_F(GestureArenaTest, AFingerDragsASourceOnlyAfterALongPressWhileTheMouseDragsItPastTheSlop) {
    arena.setLongPressDuration(0.5F);
    const std::array<GestureArena::Member, 2> members{{{.gesture = Gesture::Tap}, {.gesture = Gesture::DragSource}}};
    open(1, Device::Touch, members);
    arena.advance(0.6);
    const std::optional<GestureArena::Decision> finger = findDecision(1);
    ASSERT_TRUE(finger.has_value());
    EXPECT_EQ(finger->gesture, Gesture::DragSource);
    EXPECT_EQ(finger->reason, Reason::LongPress);

    arena.clearDecisions();
    open(0, Device::Mouse, members);
    move(0, Device::Mouse, {20.0F, 0.0F});
    const std::optional<GestureArena::Decision> mouse = findDecision(0);
    ASSERT_TRUE(mouse.has_value());
    EXPECT_EQ(mouse->gesture, Gesture::DragSource);
    EXPECT_EQ(mouse->reason, Reason::Slop);
}

// The mouse never scrolls the content of an area, while it moves a surface that pans, such as a sheet, the way a finger does.
TEST_F(GestureArenaTest, TheMouseMovesASurfaceThatPansButScrollsNoArea) {
    const std::array<GestureArena::Member, 3> members{{{.gesture = Gesture::Tap}, {.gesture = Gesture::PanVertical}, {.gesture = Gesture::ScrollVertical}}};
    open(0, Device::Mouse, members);
    move(0, Device::Mouse, {0.0F, 20.0F});
    const std::optional<GestureArena::Decision> mouse = findDecision(0);
    ASSERT_TRUE(mouse.has_value());
    EXPECT_EQ(mouse->gesture, Gesture::PanVertical);
    EXPECT_EQ(mouse->reason, Reason::Slop);

    arena.clearDecisions();
    const std::array<GestureArena::Member, 2> sideways{{{.gesture = Gesture::Tap}, {.gesture = Gesture::PanHorizontal}}};
    open(0, Device::Mouse, sideways);
    move(0, Device::Mouse, {0.0F, 20.0F});
    EXPECT_FALSE(findDecision(0).has_value());
    lift(0, Device::Mouse, {0.0F, 20.0F});
    const std::optional<GestureArena::Decision> released = findDecision(0);
    ASSERT_TRUE(released.has_value());
    EXPECT_EQ(released->gesture, Gesture::Tap);
}

TEST_F(GestureArenaTest, TheSlopIsMeasuredInPointsOfTheScreen) {
    arena.setPointsPerUnit(2.0F);
    EXPECT_FLOAT_EQ(arena.getSlop(), GestureArena::kSlopPoints / 2.0F);
    const std::array<GestureArena::Member, 1> members{{{.gesture = Gesture::ScrollVertical}}};
    open(1, Device::Touch, members);
    move(1, Device::Touch, {0.0F, 7.0F});

    const std::optional<GestureArena::Decision> decision = findDecision(1);
    ASSERT_TRUE(decision.has_value());
    EXPECT_EQ(decision->gesture, Gesture::ScrollVertical);
}

TEST_F(GestureArenaTest, APointerThatNoNodeWantsEndsAtOnce) {
    open(0, Device::Mouse, {});

    const std::optional<GestureArena::Decision> decision = findDecision(0);
    ASSERT_TRUE(decision.has_value());
    EXPECT_FALSE(decision->winner.has_value());
    EXPECT_EQ(decision->reason, Reason::Unwanted);
}

TEST_F(GestureArenaTest, ScrollsAndFlingsWithoutAllocating) {
    const std::array<GestureArena::Member, 3> members{{{.gesture = Gesture::Tap}, {.gesture = Gesture::LongPress}, {.gesture = Gesture::ScrollVertical}}};
    const std::array<GestureArena::Member, 2> gliding{{{.gesture = Gesture::Tap}, {.gesture = Gesture::ScrollVertical, .gliding = true}}};
    const test::AllocationTracker tracker;
    for (std::uint64_t finger = 1; finger <= 50; ++finger) {
        open(finger, Device::Touch, members);
        for (int step = 1; step <= 10; ++step) {
            move(finger, Device::Touch, {0.0F, static_cast<float>(step) * -8.0F});
        }

        lift(finger, Device::Touch, {0.0F, -80.0F});
        open(finger + 100, Device::Touch, gliding);
        lift(finger + 100, Device::Touch);
        arena.advance(static_cast<double>(finger));
        arena.clearDecisions();
    }

    EXPECT_EQ(tracker.getTotal(), 0U);
}

// A pen that touches the screen drags the content of an area past the slop as a finger does, while a precise pen keeps the area out and drags a source of drag and drop.
TEST_F(GestureArenaTest, APenScrollsAsAFingerUnlessItIsPrecise) {
    const std::array<GestureArena::Member, 2> members{{{.gesture = Gesture::DragSource}, {.gesture = Gesture::ScrollVertical}}};
    open(1, Device::Pen, members);
    move(1, Device::Pen, {0.0F, 20.0F});
    const std::optional<GestureArena::Decision> scrolled = findDecision(1);
    ASSERT_TRUE(scrolled.has_value());
    EXPECT_EQ(scrolled->gesture, Gesture::ScrollVertical);
    EXPECT_EQ(scrolled->reason, Reason::Slop);

    PointerEvent down = event(PointerEvent::Kind::Down, 2, Device::Pen, {});
    down.precise = true;
    arena.open(down, members);
    move(2, Device::Pen, {0.0F, 20.0F});
    const std::optional<GestureArena::Decision> dragged = findDecision(2);
    ASSERT_TRUE(dragged.has_value());
    EXPECT_EQ(dragged->gesture, Gesture::DragSource);
    EXPECT_EQ(dragged->reason, Reason::Slop);
}

} // namespace haylen::ui
