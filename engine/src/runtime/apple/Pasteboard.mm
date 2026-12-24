#import "runtime/apple/Pasteboard.hpp"

#include <TargetConditionals.h>

#if TARGET_OS_OSX
#import <AppKit/AppKit.h>
#else
#import <UIKit/UIKit.h>
#endif

#include "haylen/platform/BoundaryGuard.hpp"
#import "runtime/apple/Strings.hpp"

namespace haylen::platform::apple {

// The types of the pasteboard read without a prompt, so a pasteboard that holds text and answers none tells that the person refused.
void Pasteboard::read(std::function<void(SystemAnswer answer, std::string text)> callback) {
    // clang-format off
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        BoundaryGuard::run("the read of the clipboard", [&] {
#if TARGET_OS_OSX
            NSPasteboard* pasteboard = NSPasteboard.generalPasteboard;
            const BOOL holdsText = [pasteboard.types containsObject:NSPasteboardTypeString];
            NSString* text = holdsText ? [pasteboard stringForType:NSPasteboardTypeString] : nil;
#else
            UIPasteboard* pasteboard = UIPasteboard.generalPasteboard;
            const BOOL holdsText = pasteboard.hasStrings;
            NSString* text = holdsText ? pasteboard.string : nil;
#endif
            if (holdsText && text == nil) {
                callback({.state = SystemAnswer::State::Denied, .message = "The person has not allowed the app to read the clipboard. The system asks at the next read, or the person allows it in the settings of the system."}, {});
                return;
            }

            callback({.state = SystemAnswer::State::Granted}, Strings::toUtf8(text));
        });
    });
    // clang-format on
}

} // namespace haylen::platform::apple
