#pragma once

#import <Foundation/Foundation.h>

#include <string>

#include "haylen/platform/SystemInfo.hpp"

namespace haylen::platform::apple {

// What the Apple device that runs the app is, as the engine reports it. Every method runs on the main thread, which is the frame thread.
class System final {
  public:
    [[nodiscard]] static SystemInfo getInfo();

  private:
    // The points that a finger travels on iPhones and iPads before a scroll view of the system follows it, which UIKit has no API for.
    static constexpr float kTouchSlop = 10.0F;

    // The points of the smallest control that the Human Interface Guidelines ask for on iPhones and iPads and on Apple Vision Pro.
    static constexpr float kTouchTarget = 44.0F;
    static constexpr float kVisionTouchTarget = 60.0F;

    // The text value of a `sysctl` name, empty where the kernel has none, such as the processor name on iPhones.
    [[nodiscard]] static std::string readSysctl(const char* name);
};

} // namespace haylen::platform::apple
