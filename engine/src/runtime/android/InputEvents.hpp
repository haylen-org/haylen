#pragma once

#include <game-activity/GameActivity.h>

#include <cstdint>
#include <optional>

#include "haylen/input/Key.hpp"
#include "haylen/input/KeyModifiers.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Pen.hpp"
#include "runtime/android/MessageQueue.hpp"

namespace haylen::platform::android {

class Gamepads;

// The input events of GameActivity, which reach the app as engine events. Controllers and the scrolling of mice and touchpads go to their own readers, keys of hardware keyboards become key events together with the characters they type, touches, pens and the buttons of mice become touches in framebuffer pixels, and a pen that hovers above the screen moves the pointer.
class InputEvents final {
  public:
    // Answers on the UI thread whether the app wants a new press of a key, which it does for the keys it knows, the keys that type a character and the buttons of controllers. Every other key, such as back and the volume keys, goes on to the views and the system.
    [[nodiscard]] static bool wantsKey(const GameActivityKeyEvent& event, Gamepads& gamepads);

    // GameActivity copies the axes of pens, their pressure, tilt and orientation, only once they are enabled.
    static void enableAxes();

    // Copies a motion event on the UI thread with the samples of its touches, since its history lives in buffers that GameActivity reuses for the next event.
    [[nodiscard]] static MessageQueue::Motion copyMotion(const GameActivityMotionEvent& event);

    // Hand a key or a motion event to the app, or to the controllers that sent it. They run on the frame thread.
    static void dispatchKey(const GameActivityKeyEvent& event, Gamepads& gamepads);
    static void dispatchMotion(const MessageQueue::Motion& motion, Gamepads& gamepads);

    // The key of the app that a key code of Android names, or `Unknown` for a key that the app does not know.
    [[nodiscard]] static input::Key toKey(std::int32_t code) noexcept;

    // The time of a motion event in nanoseconds of the uptime of Android in the clock of the engine. GameActivity hands the time of a motion event in whole milliseconds.
    static constexpr std::int64_t kNanosecondsPerMillisecond = 1'000'000;
    [[nodiscard]] static std::uint64_t toEngineTime(std::int64_t nanoseconds) noexcept;

  private:
    static constexpr std::int64_t kNanosecondsPerSecond = 1'000'000'000;

    // The flag `MotionEvent.FLAG_CANCELED` of Android 13 and later, which the headers of the NDK do not name.
    static constexpr std::int32_t kCanceledFlag = 0x20;

    static void dispatchTouches(const MessageQueue::Motion& motion);
    static void dispatchSamples(const MessageQueue::Motion& motion, const Event& current, float scale);
    [[nodiscard]] static bool dispatchHover(const GameActivityMotionEvent& event);
    [[nodiscard]] static bool isPen(const GameActivityPointerAxes& pointer) noexcept;
    [[nodiscard]] static Pen readPen(const GameActivityPointerAxes& pointer) noexcept;
    [[nodiscard]] static bool typesCharacter(const GameActivityKeyEvent& event) noexcept;
    [[nodiscard]] static input::KeyModifiers toModifiers(std::int32_t metaState) noexcept;
    [[nodiscard]] static std::optional<Event::Type> toTouchType(std::int32_t action, std::int32_t flags) noexcept;
};

} // namespace haylen::platform::android
