#import "runtime/sdl/apple/HaylenRootViewController.h"

#if !TARGET_OS_OSX
#include "haylen/platform/BoundaryGuard.hpp"
#include "runtime/Process.hpp"
#import "runtime/apple/Accessibility.hpp"
#import "runtime/apple/Displays.hpp"

using haylen::platform::BoundaryGuard;
using haylen::platform::Process;
using haylen::platform::RuntimeCapabilities;

#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
#import "runtime/apple/Cutouts.hpp"
#import "runtime/apple/Fold.hpp"
#import "runtime/apple/Orientation.hpp"
#import "runtime/apple/StatusBar.hpp"
#import "runtime/apple/SystemGestures.hpp"

using haylen::platform::Window;
#endif

@implementation HaylenRootViewController

// UIKit asks the root of the window where its focus goes, so the element that holds the focus of the GUI takes the focus of UIKit through this answer.
- (NSArray<id<UIFocusEnvironment>>*)preferredFocusEnvironments {
    id<UIFocusEnvironment> elements = BoundaryGuard::run(__func__, id<UIFocusEnvironment>(nil), [] { return Process::getCurrent().getCapabilities().get<haylen::platform::apple::Accessibility>().getPreferredFocus(); });
    return elements != nil ? @[ elements ] : [super preferredFocusEnvironments];
}

#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST

// UIKit observes the regions of the view that this method reads and calls it again once one of them moves, also when an iPhone turns from one landscape to the other, which keeps the size of the view and its safe area while the cutout changes its side.
- (void)viewWillLayoutSubviews {
    [super viewWillLayoutSubviews];
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        const RuntimeCapabilities& capabilities = Process::getCurrent().getCapabilities();
        haylen::platform::apple::Fold& fold = capabilities.get<haylen::platform::apple::Fold>();
        fold.attach(self.view);
        fold.refresh(self.view);
        capabilities.get<haylen::platform::apple::Cutouts>().refresh(self.view);
    });
    // clang-format on
}

#endif

#if !TARGET_OS_TV && !TARGET_OS_MACCATALYST

// The display of the window can change with every layout of the window, such as when the person resizes the window on visionOS.
- (void)viewDidLayoutSubviews {
    [super viewDidLayoutSubviews];
    BoundaryGuard::run(__func__, [] { Process::getCurrent().getCapabilities().get<haylen::platform::apple::Displays>().followWindow(); });
}

#endif

#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST

- (BOOL)prefersStatusBarHidden {
    return BoundaryGuard::run(__func__, NO, [] { return Process::getCurrent().getCapabilities().get<haylen::platform::apple::StatusBar>().get() == Window::StatusBar::Hidden; });
}

- (UIStatusBarStyle)preferredStatusBarStyle {
    return BoundaryGuard::run(__func__, UIStatusBarStyleDefault, [] { return Process::getCurrent().getCapabilities().get<haylen::platform::apple::StatusBar>().getStyle(); });
}

- (BOOL)prefersHomeIndicatorAutoHidden {
    return BoundaryGuard::run(__func__, NO, [] { return Process::getCurrent().getCapabilities().get<haylen::platform::apple::SystemGestures>().isHomeIndicatorAutoHidden(); });
}

- (UIRectEdge)preferredScreenEdgesDeferringSystemGestures {
    return BoundaryGuard::run(__func__, UIRectEdgeNone, [] { return Process::getCurrent().getCapabilities().get<haylen::platform::apple::SystemGestures>().getDeferredEdges(); });
}

// The view controller allows the orientations that the application delegate allows, so UIKit never lays the window out in an orientation the app refuses, such as for the lock screen or a snapshot of the app in the background.
- (UIInterfaceOrientationMask)supportedInterfaceOrientations {
    return BoundaryGuard::run(__func__, UIInterfaceOrientationMaskAll, [] { return Process::getCurrent().getCapabilities().get<haylen::platform::apple::Orientation>().getSupported(); });
}

// A lock of the orientation that waits for the window to turn hears the end of every turn.
- (void)viewWillTransitionToSize:(CGSize)size withTransitionCoordinator:(id<UIViewControllerTransitionCoordinator>)coordinator {
    [super viewWillTransitionToSize:size withTransitionCoordinator:coordinator];
    [coordinator animateAlongsideTransition:nil completion:^(id<UIViewControllerTransitionCoordinatorContext>) { BoundaryGuard::run("viewWillTransitionToSize", [] { Process::getCurrent().getCapabilities().get<haylen::platform::apple::Orientation>().settle(); }); }];
}
#endif

@end
#endif
