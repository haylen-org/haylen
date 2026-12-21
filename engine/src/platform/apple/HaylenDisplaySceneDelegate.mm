#import "platform/apple/HaylenDisplaySceneDelegate.h"

#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
#include "platform/BoundaryGuard.hpp"
#include "platform/Process.hpp"
#import "platform/apple/AppleDisplays.hpp"
#import "platform/apple/AppleOutputs.hpp"

using haylen::platform::AppleDisplays;
using haylen::platform::AppleOutputs;
using haylen::platform::BoundaryGuard;
using haylen::platform::Process;

@implementation HaylenDisplaySceneDelegate

- (void)scene:(UIScene*)scene willConnectToSession:(UISceneSession*)session options:(UISceneConnectionOptions*)connectionOptions {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        self.window = [[UIWindow alloc] initWithWindowScene:static_cast<UIWindowScene*>(scene)];
        AppleOutputs::clear(self.window);
        self.window.hidden = NO;
        AppleDisplays::changed();
    });
    // clang-format on
}

- (void)sceneDidDisconnect:(UIScene*)scene {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        Process::getCurrent().getCapabilities().get<AppleOutputs>().disconnect(scene);
        AppleDisplays::changed();
    });
    // clang-format on
}

@end
#endif
