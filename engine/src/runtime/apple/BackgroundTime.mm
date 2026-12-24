#import "runtime/apple/BackgroundTime.hpp"

#if !TARGET_OS_OSX
#include "haylen/platform/BackgroundHoldsClient.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#import "runtime/apple/Strings.hpp"

namespace haylen::platform::apple {

// UIKit answers an invalid task when it gives the app no more time in the background.
bool BackgroundTime::begin(std::function<void()> expired) {
    NSString* name = Strings::toNSString(BackgroundHoldsClient::kName);
    // clang-format off
    task = [UIApplication.sharedApplication beginBackgroundTaskWithName:name expirationHandler:^{
        BoundaryGuard::run("beginBackgroundTaskWithName", [&] { expired(); });
    }];
    // clang-format on
    return task != UIBackgroundTaskInvalid;
}

void BackgroundTime::end() {
    [UIApplication.sharedApplication endBackgroundTask:task];
    task = UIBackgroundTaskInvalid;
}

} // namespace haylen::platform::apple
#endif
