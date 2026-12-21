#pragma once

#include <TargetConditionals.h>

#if !TARGET_OS_OSX
#import <UIKit/UIKit.h>

#include <functional>

namespace haylen::platform::apple {

// The time that UIKit gives an app to finish what it started once it goes to the background, as one background task of `UIApplication` that lasts while any hold of `BackgroundHoldsService` lasts. The system ends that time through the expiration handler on the main thread, which runs the expiry before the task ends, as UIKit requires. A Mac keeps every app running in the background, so it takes no such time.
class BackgroundTime final {
  public:
    [[nodiscard]] bool begin(std::function<void()> expired);
    void end();

  private:
    UIBackgroundTaskIdentifier task = UIBackgroundTaskInvalid;
};

} // namespace haylen::platform::apple
#endif
