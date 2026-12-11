#import "platform/apple/AppleDisplayFrames.hpp"

#if !TARGET_OS_OSX

#import <QuartzCore/CADisplayLink.h>

#import "platform/apple/HaylenDisplay+Runtime.h"

namespace haylen::platform {

NSHashTable<HaylenDisplay*>* AppleDisplayFrames::displays = nil;
bool AppleDisplayFrames::windowHidden = false;
void (^AppleDisplayFrames::frame)() = nil;
CADisplayLink* AppleDisplayFrames::link = nil;

void AppleDisplayFrames::setWindowHidden(bool hidden, void (^value)()) {
    windowHidden = hidden;
    frame = [value copy];
    follow();
}

void AppleDisplayFrames::add(HaylenDisplay* display) {
    if (displays == nil) {
        displays = [NSHashTable weakObjectsHashTable];
    }

    [displays addObject:display];
    follow();
}

void AppleDisplayFrames::remove(HaylenDisplay* display) {
    [displays removeObject:display];
    follow();
}

void AppleDisplayFrames::follow() {
    UIView* view = nil;
    for (HaylenDisplay* display in displays) {
        view = view != nil ? view : display.showingView;
    }

    if (!windowHidden || frame == nil) {
        view = nil;
    }

    if (link != nil && view != nil) {
        return;
    }

    [link invalidate];
    link = nil;
    if (view == nil) {
        return;
    }

#if TARGET_OS_VISION
    link = [CADisplayLink displayLinkWithTarget:HaylenDisplay.class selector:@selector(refreshFrames:)];
#else
    link = [view.window.screen displayLinkWithTarget:HaylenDisplay.class selector:@selector(refreshFrames:)];
#endif
    [link addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
}

void AppleDisplayFrames::refresh() {
    if (frame != nil) {
        frame();
    }
}

} // namespace haylen::platform

#endif
