#import "platform/apple/AppleOrientation.hpp"

#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
#include <format>
#include <utility>

#include "platform/BoundaryGuard.hpp"
#include "platform/NativeWindow.hpp"

namespace haylen::platform {

std::function<void(SystemAnswer answer)> AppleOrientation::pending;

Orientation AppleOrientation::get() {
    UIWindow* window = (__bridge UIWindow*)NativeWindow::getHandle();
    const UIInterfaceOrientation orientation = window.windowScene.interfaceOrientation;
    if (orientation == UIInterfaceOrientationUnknown) {
        const math::Vec2 size = NativeWindow::getFramebufferSize();
        return size.y > size.x ? Orientation::Portrait : Orientation::Landscape;
    }

    return UIInterfaceOrientationIsPortrait(orientation) ? Orientation::Portrait : Orientation::Landscape;
}

// UIKit refuses a request that it cannot serve during the call, as iPadOS does for a window that it turns and resizes, so a lock that UIKit took waits only for the turn of the window, and a lock to every orientation asks nothing of the window.
void AppleOrientation::lock(Orientation value, std::function<void(SystemAnswer answer)> callback) {
    answer({.state = SystemAnswer::State::Denied, .message = "A newer lock of the orientation replaced this one before the window turned."});

    const SupportedOrientations previous = getOrientations();
    getOrientations().lock(value, isPad());
    const UIInterfaceOrientationMask mask = getOrientations().get();
    UIWindow* window = (__bridge UIWindow*)NativeWindow::getHandle();
    [window.rootViewController setNeedsUpdateOfSupportedInterfaceOrientations];
    pending = std::move(callback);
    if (value == Orientation::Any) {
        answer({.state = SystemAnswer::State::Granted});
        return;
    }

    UIWindowSceneGeometryPreferencesIOS* preferences = [[UIWindowSceneGeometryPreferencesIOS alloc] initWithInterfaceOrientations:mask];

    // clang-format off
    [window.windowScene requestGeometryUpdateWithPreferences:preferences errorHandler:^(NSError* error) {
        BoundaryGuard::run("requestGeometryUpdateWithPreferences", [&] {
            getOrientations() = previous;
            [window.rootViewController setNeedsUpdateOfSupportedInterfaceOrientations];
            answer({.state = SystemAnswer::State::Unsupported, .message = std::format("The system keeps the orientation of the window. {}", error.localizedDescription.UTF8String)});
        });
    }];
    // clang-format on

    settle();
}

void AppleOrientation::settle() {
    if (!pending) {
        return;
    }

    UIWindow* window = (__bridge UIWindow*)NativeWindow::getHandle();
    const UIInterfaceOrientation orientation = window.windowScene.interfaceOrientation;
    const UIInterfaceOrientationMask turned = static_cast<UIInterfaceOrientationMask>(1U << static_cast<unsigned>(orientation));
    if (orientation != UIInterfaceOrientationUnknown && (getOrientations().get() & turned) != 0) {
        answer({.state = SystemAnswer::State::Granted});
    }
}

UIInterfaceOrientationMask AppleOrientation::getSupported() noexcept {
    return getOrientations().get();
}

// An iPad lists every orientation, as its Info.plist does, since its system turns and resizes the window of every app.
void AppleOrientation::prepare(Orientation value) {
    answer({.state = SystemAnswer::State::Denied, .message = "The app stopped before the window turned."});
    getOrientations().prepare(isPad() ? Orientation::Any : value, isPad());
}

SupportedOrientations& AppleOrientation::getOrientations() {
    static SupportedOrientations orientations;
    return orientations;
}

bool AppleOrientation::isPad() {
    return UIDevice.currentDevice.userInterfaceIdiom == UIUserInterfaceIdiomPad;
}

void AppleOrientation::answer(SystemAnswer value) {
    if (!pending) {
        return;
    }

    std::function<void(SystemAnswer answer)> callback = std::exchange(pending, {});
    callback(std::move(value));
}

static_assert(SupportedOrientations::kPortrait == UIInterfaceOrientationMaskPortrait && SupportedOrientations::kPortraitUpsideDown == UIInterfaceOrientationMaskPortraitUpsideDown && SupportedOrientations::kLandscapeLeft == UIInterfaceOrientationMaskLandscapeLeft && SupportedOrientations::kLandscapeRight == UIInterfaceOrientationMaskLandscapeRight);

} // namespace haylen::platform
#endif
