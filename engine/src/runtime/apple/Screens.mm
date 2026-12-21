#import "runtime/apple/Screens.hpp"

#include <string>

#include "haylen/core/Json.hpp"
#include "platform/ScreenRelay.hpp"
#include "runtime/NativeWindow.hpp"
#include "runtime/Process.hpp"
#import "runtime/apple/Bridge.hpp"
#import "runtime/apple/HaylenScreen+Runtime.h"

#if !TARGET_OS_OSX
#import "runtime/apple/Presenter.hpp"
#endif

namespace haylen::platform::apple {

#if !TARGET_OS_OSX && !TARGET_OS_TV
NSString* const Screens::kWindowActivity = @"dev.haylen.screen";
#endif

void Screens::addHandler(NSString* key, HaylenScreenHandler handler) {
    @synchronized(handlers) {
        handlers[key] = [handler copy];
    }
}

// The handler runs on the main queue after the frame that covered the app, like the handlers of calls, and not at all for a screen that the app gave up before.
void Screens::open(const ScreenRequest& request) {
    NSString* key = @((request.plugin + "." + request.screen).c_str());
    HaylenScreenHandler handler = nil;
    @synchronized(handlers) {
        handler = handlers[key];
    }

    if (handler == nil) {
        Process::getCurrent().getNativeReplies().getScreenRelay().finish(request.id, false, core::Json{{"message", "No screen is registered for \"" + request.plugin + "." + request.screen + "\"."}, {"code", "noHandler"}}.dump());
        return;
    }
#if TARGET_OS_OSX
    const bool windowed = NativeWindow::isOpen();
#else
    const bool windowed = Presenter::getTopmost() != nil;
#endif
    if (!windowed) {
        Process::getCurrent().getNativeReplies().getScreenRelay().finish(request.id, false, core::Json{{"message", "The app has no window to show the screen \"" + request.plugin + "." + request.screen + "\" over."}, {"code", "notActive"}}.dump());
        return;
    }

    HaylenScreen* screen = [[HaylenScreen alloc] initWithRequest:request];
    screens[@(request.id)] = screen;
    id params = Bridge::decode(request.params.json.dump(), request.params.buffers);
    dispatch_async(dispatch_get_main_queue(), ^{
      if (!screen.ended) {
          handler(params != nil ? params : @{}, screen);
      }
    });
}

void Screens::cancel(std::uint64_t id) {
    [find(id) cancel];
}

HaylenScreen* Screens::find(std::uint64_t id) const noexcept {
    return screens[@(id)];
}

void Screens::forget(std::uint64_t id) {
    [screens removeObjectForKey:@(id)];
}

} // namespace haylen::platform::apple
