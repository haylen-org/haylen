#import "platform/apple/AppleBackgroundTime.hpp"

#if !TARGET_OS_OSX
#include "haylen/platform/BackgroundHoldsClient.hpp"
#include "platform/BoundaryGuard.hpp"
#import "platform/apple/AppleStrings.hpp"

namespace haylen::platform {

UIBackgroundTaskIdentifier AppleBackgroundTime::task = UIBackgroundTaskInvalid;

// UIKit answers an invalid task when it gives the app no more time in the background.
bool AppleBackgroundTime::begin(std::function<void()> expired) {
    NSString* name = AppleStrings::toNSString(BackgroundHoldsClient::kName);
    // clang-format off
    task = [UIApplication.sharedApplication beginBackgroundTaskWithName:name expirationHandler:^{
        BoundaryGuard::run("beginBackgroundTaskWithName", [&] { expired(); });
    }];
    // clang-format on
    return task != UIBackgroundTaskInvalid;
}

void AppleBackgroundTime::end() {
    [UIApplication.sharedApplication endBackgroundTask:task];
    task = UIBackgroundTaskInvalid;
}

} // namespace haylen::platform
#endif
