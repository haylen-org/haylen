#pragma once

#include <TargetConditionals.h>

#if !TARGET_OS_OSX
#import <Foundation/Foundation.h>

namespace haylen::platform::apple {

// Keeps the frames of a UIKit app running in the background while a background task of the system lasts, such as a refresh of `BGTaskScheduler`, so the app does the work of the task and finishes it. The display link of UIKit stops in the background, so a timer of the main run loop runs the frames until the app comes back or no task lasts, and UIKit suspends the app once the plugin tells the system that the task ended. Everything runs on the main thread.
class BackgroundTaskFrames final {
  public:
    // Follows the start and end of every background task of the process from the thread that starts or ends it.
    void watch();

    // Runs the frame at `kFramesPerSecond` while the app is in the background and a task lasts, until the app comes back.
    void enterBackground(void (^value)());
    void enterForeground();

  private:
    static constexpr double kFramesPerSecond = 10.0;

    void follow();

    void (^frame)() = nil;
    NSTimer* timer = nil;
};

} // namespace haylen::platform::apple
#endif
