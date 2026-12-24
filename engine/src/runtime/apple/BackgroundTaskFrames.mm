#import "runtime/apple/BackgroundTaskFrames.hpp"

#if !TARGET_OS_OSX
#include "haylen/core/BackgroundTasks.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "runtime/Player.hpp"
#include "runtime/Process.hpp"

namespace haylen::platform::apple {

void BackgroundTaskFrames::watch() {
    // clang-format off
    Player::getKernel().getBackgroundTasks().setChange([] {
        dispatch_async(dispatch_get_main_queue(), ^{
          BoundaryGuard::run("a change of the background tasks", [] { Process::getCurrent().getCapabilities().get<BackgroundTaskFrames>().follow(); });
        });
    });
    // clang-format on
}

void BackgroundTaskFrames::enterBackground(void (^value)()) {
    frame = [value copy];
    follow();
}

void BackgroundTaskFrames::enterForeground() {
    frame = nil;
    follow();
}

void BackgroundTaskFrames::follow() {
    if (frame == nil || !Player::getKernel().getBackgroundTasks().isRunning()) {
        [timer invalidate];
        timer = nil;
        return;
    }

    if (timer != nil) {
        return;
    }

    timer = [NSTimer scheduledTimerWithTimeInterval:1.0 / kFramesPerSecond repeats:YES block:^(NSTimer*) { frame(); }];
}

} // namespace haylen::platform::apple
#endif
