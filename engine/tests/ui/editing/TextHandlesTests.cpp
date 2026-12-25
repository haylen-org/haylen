#include <gtest/gtest.h>

#include <optional>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "ui/editing/TextHandles.hpp"

namespace haylen::ui {

// Places the handles of touch editing at the ends of a selection, follows the finger that drags one and places the loupe over the line it moves.
class TextHandlesTest : public ::testing::Test {
  protected:
    using Handle = TextHandles::Handle;
    using Style = TextHandles::Style;

    static constexpr math::Rect2D kClip{0.0F, 0.0F, 400.0F, 40.0F};
    static constexpr math::Rect2D kStart{100.0F, 10.0F, 1.0F, 20.0F};
    static constexpr math::Rect2D kEnd{200.0F, 10.0F, 1.0F, 20.0F};

    void place(Style style, const math::Rect2D& start, const math::Rect2D& end) {
        handles.setStyle(style);
        handles.show();
        handles.place({.start = start, .end = end, .moving = end, .clip = kClip});
    }

    TextHandles handles;
};

// The caret has a drop under it in the standard style and no handle on Apple platforms, as each system shows it.
TEST_F(TextHandlesTest, ShowsACaretHandleOnlyInTheStandardStyle) {
    place(Style::Standard, kStart, kStart);
    ASSERT_EQ(handles.getShapes().size(), 1U);
    const TextHandles::Shape& caret = handles.getShapes()[0];
    EXPECT_EQ(caret.handle, Handle::Caret);
    EXPECT_FLOAT_EQ(caret.center.x, kStart.getCenter().x);
    EXPECT_GT(caret.center.y, kStart.getBottom());
    EXPECT_GE(caret.area.width, TextHandles::kTouchTarget);
    EXPECT_GE(caret.area.y, kStart.getBottom()) << "A tap on the line of the caret reaches the text.";

    place(Style::Apple, kStart, kStart);
    EXPECT_TRUE(handles.getShapes().empty());
}

// An Apple selection has a knob above its start and below its end, and a standard one hangs a drop under each end, on the outer side of the selection.
TEST_F(TextHandlesTest, PlacesTheKnobsOfASelectionByTheStyle) {
    place(Style::Apple, kStart, kEnd);
    ASSERT_EQ(handles.getShapes().size(), 2U);
    EXPECT_LT(handles.getShapes()[0].center.y, kStart.y);
    EXPECT_GT(handles.getShapes()[1].center.y, kEnd.getBottom());
    EXPECT_EQ(handles.getShapes()[0].stem.height, kStart.height);

    place(Style::Standard, kStart, kEnd);
    ASSERT_EQ(handles.getShapes().size(), 2U);
    EXPECT_LT(handles.getShapes()[0].center.x, kStart.x);
    EXPECT_GT(handles.getShapes()[1].center.x, kEnd.getRight());
    EXPECT_TRUE(handles.getShapes()[0].stem.isEmpty());
}

// An end that the field scrolled out of the area of its text has no handle, and hidden handles have none at all.
TEST_F(TextHandlesTest, LeavesOutTheEndsOutsideTheTextAndHiddenHandles) {
    place(Style::Standard, kStart, kEnd.translated({300.0F, 0.0F}));
    ASSERT_EQ(handles.getShapes().size(), 1U);
    EXPECT_EQ(handles.getShapes()[0].handle, Handle::Start);

    handles.hide();
    handles.place({.start = kStart, .end = kEnd, .moving = kEnd, .clip = kClip});
    EXPECT_TRUE(handles.getShapes().empty());
}

// The end follows the finger by the way it travelled since it pressed, so the end never jumps to where the finger is, and the first move tells the field that the other end now stays.
TEST_F(TextHandlesTest, MovesTheEndByTheWayTheFingerTravels) {
    place(Style::Standard, kStart, kEnd);
    const math::Vec2 knob = handles.getShapes()[1].center;
    ASSERT_EQ(handles.hitTest(knob), Handle::End);

    handles.press(Handle::End, knob);
    EXPECT_FALSE(handles.takeTarget());

    handles.drag(knob + math::Vec2{30.0F, 0.0F});
    const std::optional<TextHandles::Target> first = handles.takeTarget();
    ASSERT_TRUE(first);
    EXPECT_EQ(first->handle, Handle::End);
    EXPECT_TRUE(first->first);
    EXPECT_EQ(first->point, (kEnd.getCenter() + math::Vec2{30.0F, 0.0F}));
    EXPECT_FALSE(handles.takeTarget());

    handles.drag(knob + math::Vec2{40.0F, 0.0F});
    const std::optional<TextHandles::Target> next = handles.takeTarget();
    ASSERT_TRUE(next);
    EXPECT_FALSE(next->first);

    handles.release();
    EXPECT_FALSE(handles.getDragged());
}

// Both handles of a selection stay while one drags across the other, where the ends meet for a moment.
TEST_F(TextHandlesTest, KeepsBothHandlesWhileOneDragsAcrossTheOther) {
    place(Style::Standard, kStart, kEnd);
    handles.press(Handle::End, handles.getShapes()[1].center);
    handles.place({.start = kStart, .end = kStart, .moving = kStart, .clip = kClip});
    ASSERT_EQ(handles.getShapes().size(), 2U);
    EXPECT_EQ(handles.getShapes()[1].handle, Handle::End);
}

// The loupe shows the line of the end that moves above it, centered on the point the finger names within the text, and stays on the screen, under the handles when the line is too close to the top.
TEST_F(TextHandlesTest, PlacesTheLoupeOverTheLineAndOnTheScreen) {
    place(Style::Apple, kStart, kEnd);
    EXPECT_FALSE(handles.getLoupe(math::Rect2D{0.0F, -200.0F, 800.0F, 600.0F}));

    const math::Vec2 knob = handles.getShapes()[1].center;
    handles.press(Handle::End, knob);
    handles.drag(knob + math::Vec2{-500.0F, 0.0F});
    const std::optional<TextHandles::Loupe> above = handles.getLoupe({0.0F, -200.0F, 800.0F, 600.0F});
    ASSERT_TRUE(above);
    EXPECT_FLOAT_EQ(above->focus.x, kClip.x);
    EXPECT_FLOAT_EQ(above->focus.y, kEnd.getCenter().y);
    EXPECT_FLOAT_EQ(above->frame.x, 0.0F);
    EXPECT_LT(above->frame.getBottom(), kEnd.y);
    EXPECT_FLOAT_EQ(above->radius, above->frame.height * 0.5F);

    const std::optional<TextHandles::Loupe> below = handles.getLoupe({0.0F, 0.0F, 800.0F, 600.0F});
    ASSERT_TRUE(below);
    EXPECT_GT(below->frame.y, kEnd.getBottom());
}

} // namespace haylen::ui
