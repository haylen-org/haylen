#import "runtime/apple/Theme.hpp"

#include "haylen/platform/Theme.hpp"
#include "runtime/Process.hpp"

#if !TARGET_OS_OSX
#import "runtime/apple/HaylenThemeView.h"
#endif

namespace haylen::platform::apple {

#if TARGET_OS_OSX
void Theme::report(NSAppearance* appearance) {
    const bool dark = [[appearance bestMatchFromAppearancesWithNames:@[ NSAppearanceNameAqua, NSAppearanceNameDarkAqua ]] isEqualToString:NSAppearanceNameDarkAqua];
    Process::getCurrent().getSystemState().reportTheme(dark ? platform::Theme::Dark : platform::Theme::Light);
}
#else
void Theme::report(UITraitCollection* traits) {
    Process::getCurrent().getSystemState().reportTheme(traits.userInterfaceStyle == UIUserInterfaceStyleDark ? platform::Theme::Dark : platform::Theme::Light);
}

// The view is hidden and never takes a touch, so it only carries the traits of the window.
void Theme::observe(UIWindow* window) {
    HaylenThemeView* view = [[HaylenThemeView alloc] initWithFrame:CGRectZero];
    view.hidden = YES;
    view.userInteractionEnabled = NO;
    [window addSubview:view];
    report(window.traitCollection);
}
#endif

} // namespace haylen::platform::apple
