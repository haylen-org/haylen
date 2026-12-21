#pragma once

#include <TargetConditionals.h>

#import "haylen/platform/apple/HaylenScreen.h"

#include <cstdint>

#include "haylen/platform/ScreenRequest.hpp"

namespace haylen::platform::apple {

// The screens that the plugin classes of Apple platforms register by `<id>.<name>`, and the screens that show. Opening a screen hands it to the handler of its plugin on the main queue, which shows its UI through the `HaylenScreen`, and every screen ends exactly once through `ScreenRelay`. Registering works from any thread, and everything else runs on the main thread, which is the frame thread.
class Screens final {
  public:
    void addHandler(NSString* key, HaylenScreenHandler handler);

    // Fails the screen with the code `noHandler` when no plugin registered it, and with the code `notActive` while the app has no window to show it over.
    void open(const ScreenRequest& request);

    // Gives up a screen that the app no longer waits for, as `HaylenScreen` describes.
    void cancel(std::uint64_t id);

    // The screen that shows under the id, or `nil` once it ended.
    [[nodiscard]] HaylenScreen* find(std::uint64_t id) const noexcept;
    void forget(std::uint64_t id);

#if !TARGET_OS_OSX && !TARGET_OS_TV
    // The activity type that asks for the window of a screen, whose user info names the screen.
    static NSString* const kWindowActivity;
#endif

  private:
    NSMutableDictionary<NSString*, HaylenScreenHandler>* handlers = [NSMutableDictionary dictionary];
    NSMutableDictionary<NSNumber*, HaylenScreen*>* screens = [NSMutableDictionary dictionary];
};

} // namespace haylen::platform::apple
