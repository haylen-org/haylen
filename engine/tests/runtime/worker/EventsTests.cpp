#include <gtest/gtest.h>

#include <optional>

#include "haylen/math/Math.hpp"
#include "runtime/worker/Events.hpp"

namespace haylen::platform::worker {

TEST(WorkerEventsTest, TranslatesKeysWithTheirModifiers) {
    const std::optional<Event> down = Events::translateKey("KeyW", true, true, 1 | 8);
    ASSERT_TRUE(down);
    EXPECT_EQ(down->type, Event::Type::KeyDown);
    EXPECT_EQ(down->key, input::Key::W);
    EXPECT_TRUE(down->repeat);
    EXPECT_EQ(down->modifiers, (input::KeyModifiers{.shift = true, .super = true}));

    const std::optional<Event> up = Events::translateKey("Escape", false, false, 2 | 4);
    ASSERT_TRUE(up);
    EXPECT_EQ(up->type, Event::Type::KeyUp);
    EXPECT_EQ(up->modifiers, (input::KeyModifiers{.control = true, .alt = true}));

    EXPECT_FALSE(Events::translateKey("AudioVolumeUp", true, false, 0));
}

TEST(WorkerEventsTest, PlacesTheMouseInFramebufferPixels) {
    const std::optional<Event> move = Events::translateMouse(Events::Mouse::Move, 0, {10.0F, 20.0F}, {1.0F, -2.0F}, 0, 2.0F, false);
    ASSERT_TRUE(move);
    EXPECT_EQ(move->type, Event::Type::MouseMove);
    EXPECT_EQ(move->position, (math::Vec2{20.0F, 40.0F}));
    EXPECT_EQ(move->delta, (math::Vec2{2.0F, -4.0F}));
    EXPECT_EQ(move->rawDelta, math::Vec2{});

    const std::optional<Event> counted = Events::translateMouse(Events::Mouse::Move, 0, {10.0F, 20.0F}, {1.0F, -2.0F}, 0, 2.0F, true);
    ASSERT_TRUE(counted);
    EXPECT_EQ(counted->rawDelta, (math::Vec2{1.0F, -2.0F})) << "A lock with the raw movement keeps the counts that the browser reports.";

    const std::optional<Event> press = Events::translateMouse(Events::Mouse::Down, 2, {5.0F, 5.0F}, {}, 2, 1.5F, false);
    ASSERT_TRUE(press);
    EXPECT_EQ(press->type, Event::Type::MouseDown);
    EXPECT_EQ(press->mouseButton, input::MouseButton::Right);
    EXPECT_EQ(press->position, (math::Vec2{7.5F, 7.5F}));
    EXPECT_TRUE(press->modifiers.control);

    const std::optional<Event> middle = Events::translateMouse(Events::Mouse::Up, 1, {}, {}, 0, 1.0F, false);
    ASSERT_TRUE(middle);
    EXPECT_EQ(middle->mouseButton, input::MouseButton::Middle);
}

TEST(WorkerEventsTest, ReadsTheSideButtonsAndLeavesThoseBeyondThemOut) {
    const std::optional<Event> back = Events::translateMouse(Events::Mouse::Down, 3, {}, {}, 0, 1.0F, false);
    const std::optional<Event> forward = Events::translateMouse(Events::Mouse::Up, 4, {}, {}, 0, 1.0F, false);
    ASSERT_TRUE(back);
    ASSERT_TRUE(forward);
    EXPECT_EQ(back->mouseButton, input::MouseButton::Back);
    EXPECT_EQ(forward->mouseButton, input::MouseButton::Forward);
    EXPECT_FALSE(Events::translateMouse(Events::Mouse::Down, 5, {}, {}, 0, 1.0F, false));
}

TEST(WorkerEventsTest, KeepsTheUnitsOfAScroll) {
    const Event precise = Events::translateScroll({0.0F, -12.0F}, true, 4);
    EXPECT_EQ(precise.type, Event::Type::MouseScroll);
    EXPECT_EQ(precise.scroll, (math::Vec2{0.0F, -12.0F}));
    EXPECT_TRUE(precise.preciseScroll);
    EXPECT_TRUE(precise.modifiers.alt);
    EXPECT_FALSE(Events::translateScroll({1.0F, 0.0F}, false, 0).preciseScroll);
}

TEST(WorkerEventsTest, HandsEveryTouchWithEachChange) {
    Events events;
    const std::optional<Event> first = events.translateTouch(7, Touches::Phase::Began, {10.0F, 10.0F}, 0, 2.0F, std::nullopt);
    ASSERT_TRUE(first);
    EXPECT_EQ(first->type, Event::Type::TouchBegan);
    ASSERT_EQ(first->touchCount, 1U);
    EXPECT_EQ(first->touches[0].position, (math::Vec2{20.0F, 20.0F}));

    const std::optional<Event> second = events.translateTouch(9, Touches::Phase::Began, {30.0F, 5.0F}, 0, 2.0F, std::nullopt);
    ASSERT_TRUE(second);
    ASSERT_EQ(second->touchCount, 2U);
    EXPECT_FALSE(second->touches[0].changed);
    EXPECT_TRUE(second->touches[1].changed);

    const std::optional<Event> lifted = events.translateTouch(7, Touches::Phase::Ended, {12.0F, 10.0F}, 0, 2.0F, std::nullopt);
    ASSERT_TRUE(lifted);
    EXPECT_EQ(lifted->type, Event::Type::TouchEnded);
    EXPECT_EQ(lifted->touchCount, 2U);

    const std::optional<Event> after = events.translateTouch(9, Touches::Phase::Moved, {31.0F, 5.0F}, 0, 2.0F, std::nullopt);
    ASSERT_TRUE(after);
    ASSERT_EQ(after->touchCount, 1U);
    EXPECT_EQ(after->touches[0].id, 9U);
}

// Pointer events report the tilts of a pen in degrees and the turn of its barrel clockwise from 0 to 359 degrees.
TEST(WorkerEventsTest, CarriesWhatAPenReportsWithItsTouchAndItsHover) {
    const Pen pen = Events::readPen(0.5F, {45.0F, -90.0F}, 270.0F);
    EXPECT_EQ(pen.pressure, 0.5F);
    EXPECT_FLOAT_EQ(pen.tilt.x, math::Math::kPi / 4.0F);
    EXPECT_FLOAT_EQ(pen.tilt.y, -math::Math::kHalfPi);
    EXPECT_FLOAT_EQ(pen.rotation, -math::Math::kHalfPi);

    Events events;
    const std::optional<Event> touch = events.translateTouch(2, Touches::Phase::Began, {10.0F, 10.0F}, 0, 2.0F, pen);
    ASSERT_TRUE(touch);
    ASSERT_EQ(touch->touchCount, 1U);
    EXPECT_TRUE(touch->touches[0].fromPen);
    EXPECT_EQ(touch->touches[0].pen.pressure, 0.5F);

    const Event hover = Events::translateHover(Events::Hover::Move, {10.0F, 5.0F}, 1, 2.0F, pen);
    EXPECT_EQ(hover.type, Event::Type::MouseMove);
    EXPECT_TRUE(hover.fromPen);
    EXPECT_EQ(hover.position, (math::Vec2{20.0F, 10.0F}));
    EXPECT_TRUE(hover.modifiers.shift);
    EXPECT_EQ(Events::translateHover(Events::Hover::Enter, {}, 0, 1.0F, pen).type, Event::Type::MouseEnter);
    EXPECT_EQ(Events::translateHover(Events::Hover::Leave, {}, 0, 1.0F, pen).type, Event::Type::MouseLeave);
}

TEST(WorkerEventsTest, IgnoresAFingerThatIsNotDown) {
    Events events;
    EXPECT_FALSE(events.translateTouch(3, Touches::Phase::Moved, {}, 0, 1.0F, std::nullopt));
    EXPECT_FALSE(events.translateTouch(3, Touches::Phase::Ended, {}, 0, 1.0F, std::nullopt));
}

} // namespace haylen::platform::worker
