#pragma once

#include <memory>

#include "haylen/math/Vec2.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/platform/Window.hpp"
#include "runtime/android/Jni.hpp"

namespace haylen::platform::android {

// The pointer of a mouse over the activity, which the Java class `HaylenPointer` runs: the cursor through `PointerIcon`, the mode `hidden` through the empty icon and the mode `locked` through the pointer capture of the surface, whose mouse reports only how far it moves in the counts of the device, what it presses and how far its wheel turns. Android holds the capture only while the window has the focus, and the activity captures the pointer again once its window gets the focus back.
class Pointer final {
  public:
    explicit Pointer(std::shared_ptr<Jni> value);

    void setCursor(platform::Window::Cursor value);
    [[nodiscard]] SystemAnswer setMouseMode(platform::Window::MouseMode value, bool raw);

    static void receiveMove(math::Vec2 position, math::Vec2 delta, bool raw);
    static void receiveButton(int button, bool pressed, math::Vec2 position);
    static void receiveScroll(math::Vec2 position, math::Vec2 steps);

  private:
    std::shared_ptr<Jni> jni;
    Jni::Method setCursorMethod;
    Jni::Method setModeMethod;
};

} // namespace haylen::platform::android
