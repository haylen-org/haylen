#import "platform/sdl/apple/HaylenRootViewController.h"

#if (TARGET_OS_IOS && !TARGET_OS_MACCATALYST) || TARGET_OS_VISION
#include "platform/BoundaryGuard.hpp"
#include "platform/Process.hpp"
#import "platform/apple/AppleDisplays.hpp"

using haylen::platform::AppleDisplays;
using haylen::platform::BoundaryGuard;
using haylen::platform::Process;
using haylen::platform::RuntimeCapabilities;

#if !TARGET_OS_VISION
#import "platform/apple/AppleCutouts.hpp"
#import "platform/apple/AppleFold.hpp"
#import "platform/apple/AppleOrientation.hpp"
#import "platform/apple/AppleStatusBar.hpp"
#import "platform/apple/AppleSystemGestures.hpp"

using haylen::platform::AppleCutouts;
using haylen::platform::AppleFold;
using haylen::platform::AppleOrientation;
using haylen::platform::AppleStatusBar;
using haylen::platform::AppleSystemGestures;
using haylen::platform::Window;
#endif

@implementation HaylenRootViewController

// The fold of a foldable iPhone, the cutouts of the screen and the display of the window move with every layout of the window, such as when the device turns or folds, or when the person resizes the window on visionOS.
- (void)viewDidLayoutSubviews {
    [super viewDidLayoutSubviews];
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        const RuntimeCapabilities& capabilities = Process::getCurrent().getCapabilities();
#if !TARGET_OS_VISION
        AppleFold& fold = capabilities.get<AppleFold>();
        fold.attach(self.view);
        fold.refresh(self.view);
        capabilities.get<AppleCutouts>().refresh(self.view);
#endif
        capabilities.get<AppleDisplays>().followWindow();
    });
    // clang-format on
}

#if !TARGET_OS_VISION

- (BOOL)prefersStatusBarHidden {
    return BoundaryGuard::run(__func__, NO, [] { return Process::getCurrent().getCapabilities().get<AppleStatusBar>().get() == Window::StatusBar::Hidden; });
}

- (UIStatusBarStyle)preferredStatusBarStyle {
    return BoundaryGuard::run(__func__, UIStatusBarStyleDefault, [] { return Process::getCurrent().getCapabilities().get<AppleStatusBar>().getStyle(); });
}

- (BOOL)prefersHomeIndicatorAutoHidden {
    return BoundaryGuard::run(__func__, NO, [] { return Process::getCurrent().getCapabilities().get<AppleSystemGestures>().isHomeIndicatorAutoHidden(); });
}

- (UIRectEdge)preferredScreenEdgesDeferringSystemGestures {
    return BoundaryGuard::run(__func__, UIRectEdgeNone, [] { return Process::getCurrent().getCapabilities().get<AppleSystemGestures>().getDeferredEdges(); });
}

// The view controller allows the orientations that the application delegate allows, so UIKit never lays the window out in an orientation the app refuses, such as for the lock screen or a snapshot of the app in the background.
- (UIInterfaceOrientationMask)supportedInterfaceOrientations {
    return BoundaryGuard::run(__func__, UIInterfaceOrientationMaskAll, [] { return Process::getCurrent().getCapabilities().get<AppleOrientation>().getSupported(); });
}

// A lock of the orientation that waits for the window to turn hears the end of every turn.
- (void)viewWillTransitionToSize:(CGSize)size withTransitionCoordinator:(id<UIViewControllerTransitionCoordinator>)coordinator {
    [super viewWillTransitionToSize:size withTransitionCoordinator:coordinator];
    [coordinator animateAlongsideTransition:nil completion:^(id<UIViewControllerTransitionCoordinatorContext>) { BoundaryGuard::run("viewWillTransitionToSize", [] { Process::getCurrent().getCapabilities().get<AppleOrientation>().settle(); }); }];
}
#endif

@end
#endif
