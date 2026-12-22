#pragma once

#include <TargetConditionals.h>

#if !TARGET_OS_OSX
#import <UIKit/UIKit.h>

@class CADisplayLink;
@class HaylenDisplay;

namespace haylen::platform::apple {

// Keeps the frames of a UIKit app running while its window is in the background and a display of a plugin still shows the app, such as the car display of CarPlay while the phone is locked, or an immersive space of visionOS while the window is closed. The display link of the window stops in the background, so a display link of the display runs the frames at its refreshes until the window comes back or no display of a plugin shows the app: the display link of the screen of its window where the platform has screens, and on visionOS, which has none, the display link that the system paces for the scenes of the app. Everything runs on the main thread.
class DisplayFrames final {
  public:
    // Tells whether the window of the app is in the background, with the frame that runs meanwhile, or `nil` once it comes back.
    void setWindowHidden(bool hidden, void (^_Nullable frame)());

    void add(HaylenDisplay* _Nonnull display);
    void remove(HaylenDisplay* _Nonnull display);

    // Tells whether an immersive space of the app shows, which keeps the frames running like a display.
    void setImmersive(bool shown);

    // Runs the frames from the first display or the immersive space that shows the app while the window is hidden, and stops them otherwise.
    void follow();

    void refresh();

  private:
    NSHashTable<HaylenDisplay*>* _Nonnull displays = [NSHashTable weakObjectsHashTable];
    bool windowHidden = false;
    bool immersive = false;
    void (^_Nullable frame)() = nil;
    CADisplayLink* _Nullable link = nil;
};

} // namespace haylen::platform::apple

#endif
