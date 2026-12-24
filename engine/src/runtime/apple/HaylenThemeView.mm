#import "runtime/apple/HaylenThemeView.h"

#if !TARGET_OS_OSX
#include "haylen/platform/BoundaryGuard.hpp"
#import "runtime/apple/Theme.hpp"

using haylen::platform::BoundaryGuard;

@implementation HaylenThemeView

#if TARGET_OS_VISION
// The system of visionOS reports changes of traits only to the handlers that a view registers for them.
- (instancetype)initWithFrame:(CGRect)frame {
    self = [super initWithFrame:frame];
    [self registerForTraitChanges:@[ UITraitUserInterfaceStyle.class ] withHandler:^(HaylenThemeView* view, UITraitCollection*) { BoundaryGuard::run("registerForTraitChanges", [&] { haylen::platform::apple::Theme::report(view.traitCollection); }); }];
    return self;
}
#else
- (void)traitCollectionDidChange:(UITraitCollection*)previousTraitCollection {
    [super traitCollectionDidChange:previousTraitCollection];

    if (previousTraitCollection == nil || previousTraitCollection.userInterfaceStyle != self.traitCollection.userInterfaceStyle) {
        BoundaryGuard::run(__func__, [&] { haylen::platform::apple::Theme::report(self.traitCollection); });
    }
}
#endif

@end
#endif
