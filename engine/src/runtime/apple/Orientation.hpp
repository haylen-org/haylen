#pragma once

#include <TargetConditionals.h>

#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
#import <UIKit/UIKit.h>

#include <functional>

#include "haylen/platform/Orientation.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "runtime/SupportedOrientations.hpp"

namespace haylen::platform::apple {

// The orientation of the screen of an iPhone or iPad. Until the app locks another, the orientations of its `haylen.json` apply on an iPhone, and every orientation on an iPad, whose system turns and resizes the window of every app and refuses each lock.
class Orientation final {
  public:
    [[nodiscard]] static platform::Orientation get();

    // Keeps the window in the orientations of the lock and answers once the window turned to one of them, or with `Unsupported` and the reason of the system when it keeps the orientation of the window, as iPadOS does for the windows that it turns and resizes. A newer lock answers the one that waits with `Denied`.
    void lock(platform::Orientation value, std::function<void(SystemAnswer answer)> callback);

    // Answers the lock that waits once the window turned to one of its orientations, which the view controller of the window calls at the end of every turn.
    void settle();

    // Takes the orientation of `haylen.json` before the window of an app opens.
    void prepare(platform::Orientation value);

    // The orientations the app allows now, which the application delegate and the view controller of the window answer UIKit with.
    [[nodiscard]] UIInterfaceOrientationMask getSupported() const noexcept {
        return orientations.get();
    }

  private:
    [[nodiscard]] static bool isPad();
    void answer(SystemAnswer value);

    SupportedOrientations orientations;
    std::function<void(SystemAnswer answer)> pending;
};

} // namespace haylen::platform::apple
#endif
