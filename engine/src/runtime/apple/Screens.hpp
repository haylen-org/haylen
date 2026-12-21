#pragma once

#include <TargetConditionals.h>

#import "haylen/platform/apple/HaylenScreen.h"

#include <cstdint>

#include "haylen/platform/ScreenRequest.hpp"

namespace haylen::platform::apple {

// The openers of the screens that the plugin classes of Apple platforms add by `<id>.<name>`, and the screens that show. Opening a screen hands it to the opener of its plugin on the main queue, which shows its UI through the `HaylenScreen`, and every screen ends exactly once through `ScreenRelay`. Adding and removing openers works from any thread, and everything else runs on the main thread, which is the frame thread.
class Screens final {
  public:
    // Returns the copy of the opener that the screens keep, which names it to `removeOpener`.
    HaylenScreenOpener addOpener(NSString* key, HaylenScreenOpener opener);

    // Removes the opener of the screen while it is the one that `addOpener` kept, so a later opener of the screen stays.
    void removeOpener(NSString* key, HaylenScreenOpener opener);

    // Fails the screen with the code `noHandler` when no plugin added its opener, and with the code `notActive` while the app has no window to show it over.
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
    NSMutableDictionary<NSString*, HaylenScreenOpener>* openers = [NSMutableDictionary dictionary];
    NSMutableDictionary<NSNumber*, HaylenScreen*>* screens = [NSMutableDictionary dictionary];
};

} // namespace haylen::platform::apple
