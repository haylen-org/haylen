#pragma once

#include <TargetConditionals.h>

#if !TARGET_OS_OSX
#import <UIKit/UIKit.h>

@class CADisplayLink;
@class HaylenDisplay;

namespace haylen::platform {

// Keeps the frames of a UIKit app running while its window is in the background and a display of a plugin still shows the app, such as the car display of CarPlay while the phone is locked. The display link of the window stops in the background, so a display link of the display runs the frames at its refreshes until the window comes back or no display of a plugin shows the app: the display link of the screen of its window where the platform has screens, and on visionOS, which has none, the display link that the system paces for the scenes of the app. Everything runs on the main thread.
class AppleDisplayFrames final {
  public:
    // Tells whether the window of the app is in the background, with the frame that runs meanwhile, or `nil` once it comes back.
    static void setWindowHidden(bool hidden, void (^_Nullable frame)());

    static void add(HaylenDisplay* _Nonnull display);
    static void remove(HaylenDisplay* _Nonnull display);

    // Runs the frames from the first display that shows the app while the window is hidden, and stops them otherwise.
    static void follow();

    static void refresh();

  private:
    static NSHashTable<HaylenDisplay*>* _Nullable displays;
    static bool windowHidden;
    static void (^_Nullable frame)();
    static CADisplayLink* _Nullable link;
};

} // namespace haylen::platform

#endif
