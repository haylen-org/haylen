#import "runtime/apple/DisplayFrames.hpp"

#if !TARGET_OS_OSX

#import <QuartzCore/CADisplayLink.h>

#import "runtime/apple/HaylenDisplay+Runtime.h"

namespace haylen::platform::apple {

void DisplayFrames::setWindowHidden(bool hidden, void (^value)()) {
    windowHidden = hidden;
    frame = [value copy];
    follow();
}

void DisplayFrames::add(HaylenDisplay* display) {
    [displays addObject:display];
    follow();
}

void DisplayFrames::remove(HaylenDisplay* display) {
    [displays removeObject:display];
    follow();
}

void DisplayFrames::setImmersive(bool shown) {
    immersive = shown;
    follow();
}

void DisplayFrames::follow() {
    UIView* view = nil;
    for (HaylenDisplay* display in displays) {
        view = view != nil ? view : display.showingView;
    }

    const bool shown = windowHidden && frame != nil && (view != nil || immersive);
    if (link != nil && shown) {
        return;
    }

    [link invalidate];
    link = nil;
    if (!shown) {
        return;
    }

#if TARGET_OS_VISION
    link = [CADisplayLink displayLinkWithTarget:HaylenDisplay.class selector:@selector(refreshFrames:)];
#else
    link = [view.window.screen displayLinkWithTarget:HaylenDisplay.class selector:@selector(refreshFrames:)];
#endif
    [link addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
}

void DisplayFrames::refresh() {
    if (frame != nil) {
        frame();
    }
}

} // namespace haylen::platform::apple

#endif
