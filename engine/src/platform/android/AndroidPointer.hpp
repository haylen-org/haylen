#pragma once

#include <memory>

#include "haylen/math/Vec2.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/platform/Window.hpp"
#include "platform/android/AndroidJni.hpp"

namespace haylen::platform {

// The pointer of a mouse over the activity, which the Java class `HaylenPointer` runs: the cursor through `PointerIcon`, the mode `hidden` through the empty icon and the mode `locked` through the pointer capture of the surface, whose mouse reports only how far it moves, what it presses and how far its wheel turns. Android holds the capture only while the window has the focus, and the activity captures the pointer again once its window gets the focus back.
class AndroidPointer final {
  public:
    explicit AndroidPointer(std::shared_ptr<AndroidJni> value);

    void setCursor(Window::Cursor value);
    [[nodiscard]] SystemAnswer setMouseMode(Window::MouseMode value);

    static void receiveMove(math::Vec2 position, math::Vec2 delta);
    static void receiveButton(int button, bool pressed, math::Vec2 position);
    static void receiveScroll(math::Vec2 position, math::Vec2 steps);

  private:
    std::shared_ptr<AndroidJni> jni;
    AndroidJni::Method setCursorMethod;
    AndroidJni::Method setModeMethod;
};

} // namespace haylen::platform
