#import "runtime/apple/HaylenDisplaySceneDelegate.h"

#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
#include "haylen/platform/BoundaryGuard.hpp"
#include "runtime/Process.hpp"
#import "runtime/apple/Displays.hpp"
#import "runtime/apple/Outputs.hpp"

using haylen::platform::BoundaryGuard;
using haylen::platform::Process;

@implementation HaylenDisplaySceneDelegate

- (void)scene:(UIScene*)scene willConnectToSession:(UISceneSession*)session options:(UISceneConnectionOptions*)connectionOptions {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        self.window = [[UIWindow alloc] initWithWindowScene:static_cast<UIWindowScene*>(scene)];
        haylen::platform::apple::Outputs::clear(self.window);
        self.window.hidden = NO;
        haylen::platform::apple::Displays::changed();
    });
    // clang-format on
}

- (void)sceneDidDisconnect:(UIScene*)scene {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        Process::getCurrent().getCapabilities().get<haylen::platform::apple::Outputs>().disconnect(scene);
        haylen::platform::apple::Displays::changed();
    });
    // clang-format on
}

@end
#endif
