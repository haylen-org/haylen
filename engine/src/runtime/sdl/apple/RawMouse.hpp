#pragma once

#include <TargetConditionals.h>

#if TARGET_OS_OSX
#include "haylen/math/Vec2.hpp"

namespace haylen::platform::sdl::apple {

// The raw movement of the mice of a Mac, which GameController reports in the counts of each device without the acceleration of the system, while the relative moves of SDL on macOS keep it. While it follows them, each move of a mouse reaches the app as a move of the window that reports only its raw delta, at the place where SDL holds the pointer. Every method runs on the main thread, which is the frame thread of SDL.
class RawMouse final {
  public:
    RawMouse() = default;
    RawMouse(const RawMouse&) = delete;
    RawMouse& operator=(const RawMouse&) = delete;

    // Follows the mice that are connected and those that connect later, or stops.
    void follow(bool value);

  private:
    void watch(const void* mouse);
    void move(math::Vec2 counts) const;

    bool following = false;
    bool watching = false;
};

} // namespace haylen::platform::sdl::apple
#endif
