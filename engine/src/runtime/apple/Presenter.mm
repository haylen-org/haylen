#import "runtime/apple/Presenter.hpp"

#if !TARGET_OS_OSX
#include "runtime/NativeWindow.hpp"

namespace haylen::platform::apple {

UIViewController* Presenter::getTopmost() noexcept {
    if (!NativeWindow::isOpen()) {
        return nil;
    }

    UIViewController* top = ((__bridge UIWindow*)NativeWindow::getHandle()).rootViewController;
    while (top.presentedViewController != nil && !top.presentedViewController.isBeingDismissed) {
        top = top.presentedViewController;
    }

    return top;
}

} // namespace haylen::platform::apple
#endif
