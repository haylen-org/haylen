#pragma once

#include <TargetConditionals.h>

#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
#import <UIKit/UIKit.h>

#include <functional>

#include "haylen/platform/Orientation.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "platform/SupportedOrientations.hpp"

namespace haylen::platform {

// The orientation of the screen of an iPhone or iPad. Until an app locks it, the orientations of its `haylen.json` apply on an iPhone, and every orientation on an iPad, whose system turns and resizes the window of every app.
class AppleOrientation final {
  public:
    [[nodiscard]] static Orientation get();

    // Keeps the window in the orientations of the lock and answers once the window turned to one of them, or with `Unsupported` and the reason of the system when it keeps the orientation of the window, as iPadOS does for the windows that it turns and resizes. A newer lock answers the one that waits with `Denied`.
    static void lock(Orientation value, std::function<void(SystemAnswer answer)> callback);

    // Answers the lock that waits once the window turned to one of its orientations, which the view controller of the window calls at the end of every turn.
    static void settle();

    // Takes the orientation of `haylen.json` before the window of an app opens.
    static void prepare(Orientation value);

    // The orientations the app allows now, which the application delegate and the view controller of the window answer UIKit with.
    [[nodiscard]] static UIInterfaceOrientationMask getSupported() noexcept;

  private:
    [[nodiscard]] static SupportedOrientations& getOrientations();
    [[nodiscard]] static bool isPad();
    static void answer(SystemAnswer value);

    static std::function<void(SystemAnswer answer)> pending;
};

} // namespace haylen::platform
#endif
