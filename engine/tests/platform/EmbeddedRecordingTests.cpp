#include <gtest/gtest.h>

#include <cstddef>
#include <initializer_list>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "haylen/input/GamepadButton.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/input/MouseButton.hpp"
#include "haylen/platform/EmbeddedRecording.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/GamepadLabels.hpp"
#include "haylen/platform/TextInput.hpp"

namespace haylen::platform {

class EmbeddedRecordingTest : public ::testing::Test {
  protected:
    // The recording after it became bytes and was read again.
    [[nodiscard]] static EmbeddedRecording copy(const EmbeddedRecording& recording) {
        return EmbeddedRecording::decode(recording.encode());
    }
};

TEST_F(EmbeddedRecordingTest, KeepsTheInputOfEveryFrame) {
    EmbeddedRecording recording(640, 360);
    recording.add({.seconds = 1.0 / 60.0});

    Event press{.type = Event::Type::MouseDown, .mouseButton = input::MouseButton::Right, .position = {12.5F, 40.25F}};
    press.time = EmbeddedRecording::kStart + 16'000'000U;
    press.modifiers.shift = true;
    Event finger{.type = Event::Type::TouchBegan};
    finger.touchCount = 1;
    finger.touches[0] = {.id = std::numeric_limits<std::uint64_t>::max(), .position = {7.0F, 8.0F}, .changed = true};
    Event wheel{.type = Event::Type::MouseScroll, .scroll = {0.0F, -3.5F}, .preciseScroll = true, .scrollPhase = Event::ScrollPhase::Changed};
    recording.add({.seconds = 0.02, .events = {press, finger, wheel, {.type = Event::Type::KeyDown, .key = input::Key::A, .posted = true}}, .hostFrameRate = 50});

    const EmbeddedRecording read = copy(recording);
    EXPECT_EQ(read.getWidth(), 640);
    EXPECT_EQ(read.getHeight(), 360);
    EXPECT_DOUBLE_EQ(read.getDuration(), 1.0 / 60.0 + 0.02);
    ASSERT_EQ(read.getFrames().size(), 2U);
    EXPECT_TRUE(read.getFrames()[0].events.empty());
    EXPECT_EQ(read.getFrames()[0].hostFrameRate, std::nullopt);
    EXPECT_EQ(read.getFrames()[1].hostFrameRate, 50);
    ASSERT_EQ(read.getFrames()[1].events.size(), 4U);

    const Event& readPress = read.getFrames()[1].events[0];
    EXPECT_EQ(readPress.type, Event::Type::MouseDown);
    EXPECT_EQ(readPress.mouseButton, input::MouseButton::Right);
    EXPECT_EQ(readPress.position, press.position);
    EXPECT_EQ(readPress.time, press.time);
    EXPECT_TRUE(readPress.modifiers.shift);

    const Event& readFinger = read.getFrames()[1].events[1];
    ASSERT_EQ(readFinger.touchCount, 1U);
    EXPECT_EQ(readFinger.touches[0].id, finger.touches[0].id);
    EXPECT_EQ(readFinger.touches[0].position, finger.touches[0].position);
    EXPECT_TRUE(readFinger.touches[0].changed);
    EXPECT_EQ(readFinger.time, 0U);

    const Event& readWheel = read.getFrames()[1].events[2];
    EXPECT_EQ(readWheel.scroll, wheel.scroll);
    EXPECT_TRUE(readWheel.preciseScroll);
    EXPECT_EQ(readWheel.scrollPhase, Event::ScrollPhase::Changed);
    EXPECT_EQ(read.getFrames()[1].events[3].key, input::Key::A);
    EXPECT_TRUE(read.getFrames()[1].events[3].posted);
}

TEST_F(EmbeddedRecordingTest, KeepsTheTextOfAField) {
    Event edit{.type = Event::Type::TextEdited};
    edit.textEdit = {.field = 3, .revision = 9, .text = "Olá", .selectionStart = 1, .selectionEnd = 3, .compositionStart = 0, .compositionEnd = 2};
    Event action{.type = Event::Type::TextAction};
    action.textAction = TextInput::Action::Submit;
    EmbeddedRecording recording(64, 64);
    recording.add({.seconds = 0.0, .events = {edit, action}});

    const EmbeddedRecording read = copy(recording);
    ASSERT_EQ(read.getFrames().size(), 1U);
    ASSERT_EQ(read.getFrames()[0].events.size(), 2U);
    const TextInput::Edit& readEdit = read.getFrames()[0].events[0].textEdit;
    EXPECT_EQ(readEdit.field, 3U);
    EXPECT_EQ(readEdit.revision, 9U);
    EXPECT_EQ(readEdit.text, "Olá");
    EXPECT_EQ(readEdit.selectionStart, 1);
    EXPECT_EQ(readEdit.selectionEnd, 3);
    EXPECT_EQ(readEdit.compositionEnd, 2);
    EXPECT_EQ(read.getFrames()[0].events[1].textAction, TextInput::Action::Submit);
}

TEST_F(EmbeddedRecordingTest, KeepsTheGamepadsThatChanged) {
    EmbeddedRecording::Gamepad pad{.slot = 1, .connected = true, .name = "Pad", .labels = GamepadLabels::Unknown};
    pad.buttons[static_cast<std::size_t>(input::GamepadButton::South)] = true;
    pad.pressed[static_cast<std::size_t>(input::GamepadButton::East)] = true;
    pad.axes[0] = -0.375F;
    EmbeddedRecording recording(64, 64);
    recording.add({.seconds = 0.01, .gamepads = {pad}});
    recording.add({.seconds = 0.01, .gamepads = {{.slot = 1}}});

    const EmbeddedRecording read = copy(recording);
    ASSERT_EQ(read.getFrames().size(), 2U);
    ASSERT_EQ(read.getFrames()[0].gamepads.size(), 1U);
    EXPECT_EQ(read.getFrames()[0].gamepads[0], pad);
    ASSERT_EQ(read.getFrames()[1].gamepads.size(), 1U);
    EXPECT_FALSE(read.getFrames()[1].gamepads[0].connected);
}

TEST_F(EmbeddedRecordingTest, LeavesOutWhatBelongsToTheAppAroundIt) {
    EXPECT_TRUE(EmbeddedRecording::keeps({.type = Event::Type::KeyDown}));
    EXPECT_TRUE(EmbeddedRecording::keeps({.type = Event::Type::FocusLost}));
    EXPECT_FALSE(EmbeddedRecording::keeps({.type = Event::Type::Resized}));
    EXPECT_FALSE(EmbeddedRecording::keeps({.type = Event::Type::Suspended}));
}

TEST_F(EmbeddedRecordingTest, RefusesWhatIsNoRecording) {
    // clang-format off
    const std::initializer_list<std::string_view> damaged{
        "",
        "[]",
        R"({"version": 2, "width": 64, "height": 64})",
        R"({"version": 1, "width": 64, "height": 64, "frames": []})",
        R"({"version": 2, "width": 64, "height": 64, "frames": [{"seconds": -1}]})",
        R"({"version": 2, "width": 64, "height": 64, "frames": [{"seconds": 0, "extra": 1}]})",
        R"({"version": 2, "width": 64, "height": 64, "frames": [{"seconds": 0, "hostFrameRate": 0}]})",
        R"({"version": 2, "width": 64, "height": 64, "frames": [{"seconds": 0, "events": [{"type": "resized"}]}]})",
        R"({"version": 2, "width": 64, "height": 64, "frames": [{"seconds": 0, "events": [{"type": "nothing"}]}]})",
        R"({"version": 2, "width": 64, "height": 64, "frames": [{"seconds": 0, "events": [{"type": "touchBegan", "touches": [1]}]}]})",
        R"({"version": 2, "width": 64, "height": 64, "frames": [{"seconds": 0, "gamepads": [{"slot": 400, "connected": false}]}]})",
        R"({"version": 2, "width": 64, "height": 64, "frames": [{"seconds": 0, "gamepads": [{"slot": 0, "connected": true, "name": "Pad", "labels": "unknown", "buttons": [], "axes": [0]}]}]})",
    };
    // clang-format on
    for (const std::string_view bytes : damaged) {
        EXPECT_THROW(static_cast<void>(EmbeddedRecording::decode(bytes)), std::invalid_argument) << bytes;
    }
}

} // namespace haylen::platform
