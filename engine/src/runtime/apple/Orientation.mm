#import "runtime/apple/Orientation.hpp"

#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
#include <format>
#include <utility>

#include "haylen/platform/BoundaryGuard.hpp"
#include "runtime/NativeWindow.hpp"

namespace haylen::platform::apple {

platform::Orientation Orientation::get() {
    UIWindow* window = (__bridge UIWindow*)NativeWindow::getHandle();
    const UIInterfaceOrientation orientation = window.windowScene.interfaceOrientation;
    if (orientation == UIInterfaceOrientationUnknown) {
        const math::Vec2 size = NativeWindow::getFramebufferSize();
        return size.y > size.x ? platform::Orientation::Portrait : platform::Orientation::Landscape;
    }

    return UIInterfaceOrientationIsPortrait(orientation) ? platform::Orientation::Portrait : platform::Orientation::Landscape;
}

// UIKit refuses a request that it cannot serve during the call, as iPadOS does for a window that it turns and resizes, so a lock that UIKit took waits only for the turn of the window, and a lock to every orientation asks nothing of the window. A lock that keeps the orientations as they are, such as the one that every app starts with, asks nothing either, since UIKit already holds the window in them.
void Orientation::lock(platform::Orientation value, std::function<void(SystemAnswer answer)> callback) {
    answer({.state = SystemAnswer::State::Denied, .message = "A newer lock of the orientation replaced this one before the window turned."});

    const SupportedOrientations previous = orientations;
    orientations.lock(value, isPad());
    const UIInterfaceOrientationMask mask = orientations.get();
    UIWindow* window = (__bridge UIWindow*)NativeWindow::getHandle();
    [window.rootViewController setNeedsUpdateOfSupportedInterfaceOrientations];
    pending = std::move(callback);
    if (value == platform::Orientation::Any) {
        answer({.state = SystemAnswer::State::Granted});
        return;
    }

    if (mask == previous.get()) {
        settle();
        return;
    }

    UIWindowSceneGeometryPreferencesIOS* preferences = [[UIWindowSceneGeometryPreferencesIOS alloc] initWithInterfaceOrientations:mask];

    // clang-format off
    [window.windowScene requestGeometryUpdateWithPreferences:preferences errorHandler:^(NSError* error) {
        BoundaryGuard::run("requestGeometryUpdateWithPreferences", [&] {
            orientations = previous;
            [window.rootViewController setNeedsUpdateOfSupportedInterfaceOrientations];
            answer({.state = SystemAnswer::State::Unsupported, .message = std::format("The system keeps the orientation of the window. {}", error.localizedDescription.UTF8String)});
        });
    }];
    // clang-format on

    settle();
}

void Orientation::settle() {
    if (!pending) {
        return;
    }

    UIWindow* window = (__bridge UIWindow*)NativeWindow::getHandle();
    const UIInterfaceOrientation orientation = window.windowScene.interfaceOrientation;
    const UIInterfaceOrientationMask turned = static_cast<UIInterfaceOrientationMask>(1U << static_cast<unsigned>(orientation));
    if (orientation != UIInterfaceOrientationUnknown && (orientations.get() & turned) != 0) {
        answer({.state = SystemAnswer::State::Granted});
    }
}

// An iPad lists every orientation, as its Info.plist does, since its system turns and resizes the window of every app.
void Orientation::prepare(platform::Orientation value) {
    answer({.state = SystemAnswer::State::Denied, .message = "The app stopped before the window turned."});
    orientations.prepare(isPad() ? platform::Orientation::Any : value, isPad());
}

bool Orientation::isPad() {
    return UIDevice.currentDevice.userInterfaceIdiom == UIUserInterfaceIdiomPad;
}

void Orientation::answer(SystemAnswer value) {
    if (!pending) {
        return;
    }

    std::function<void(SystemAnswer answer)> callback = std::exchange(pending, {});
    callback(std::move(value));
}

static_assert(SupportedOrientations::kPortrait == UIInterfaceOrientationMaskPortrait && SupportedOrientations::kPortraitUpsideDown == UIInterfaceOrientationMaskPortraitUpsideDown && SupportedOrientations::kLandscapeLeft == UIInterfaceOrientationMaskLandscapeLeft && SupportedOrientations::kLandscapeRight == UIInterfaceOrientationMaskLandscapeRight);

} // namespace haylen::platform::apple
#endif
