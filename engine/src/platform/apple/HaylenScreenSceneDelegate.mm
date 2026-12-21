#import "platform/apple/HaylenScreenSceneDelegate.h"

#if !TARGET_OS_OSX && !TARGET_OS_TV
#include "platform/BoundaryGuard.hpp"
#include "platform/Process.hpp"
#import "platform/apple/AppleScreens.hpp"
#import "platform/apple/HaylenScreen+Runtime.h"

using haylen::platform::AppleScreens;
using haylen::platform::BoundaryGuard;
using haylen::platform::Process;

@implementation HaylenScreenSceneDelegate {
    HaylenScreen* screen;
}

- (void)scene:(UIScene*)scene willConnectToSession:(UISceneSession*)session options:(UISceneConnectionOptions*)connectionOptions {
    for (NSUserActivity* activity in connectionOptions.userActivities) {
        if ([activity.activityType isEqualToString:AppleScreens::kWindowActivity]) {
            const std::uint64_t named = [activity.userInfo[@"screen"] unsignedLongLongValue];
            screen = BoundaryGuard::run(__func__, nil, [named] { return Process::getCurrent().getCapabilities().get<AppleScreens>().find(named); });
        }
    }

    if (screen == nil) {
        [UIApplication.sharedApplication requestSceneSessionDestruction:session options:nil errorHandler:nil];
        return;
    }

    self.window = [screen windowForScene:static_cast<UIWindowScene*>(scene)];
    [self.window makeKeyAndVisible];
}

- (void)sceneDidDisconnect:(UIScene*)scene {
    [screen dismissed];
    screen = nil;
    self.window = nil;
    [UIApplication.sharedApplication requestSceneSessionDestruction:scene.session options:nil errorHandler:nil];
}

@end
#endif
