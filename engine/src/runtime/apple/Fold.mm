#import "runtime/apple/Fold.hpp"

#if TARGET_OS_IOS && !TARGET_OS_MACCATALYST
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "runtime/NativeWindow.hpp"

namespace haylen::platform::apple {

// A device without a hinge never calls the handler, and a release before iOS 27.1 has neither the interaction nor the regions.
void Fold::attach(UIView* view) {
    if (@available(iOS 27.1, *)) {
        if (followed == view) {
            return;
        }

        followed = view;
        // clang-format off
        UIHingeInteraction* hinge = [[UIHingeInteraction alloc] initWithUpdateHandler:^(UIHingeInteraction*, UIHingeInteractionUpdate* update) {
            halfOpened = update.hinge != nil && update.hinge.status == UIHingeStatusPartiallyOpen;
            BoundaryGuard::run("UIHingeInteraction", [this] { refresh(followed); });
        }];
        // clang-format on
        [view addInteraction:hinge];
        refresh(view);
    }
}

// The region is in the points of the view, which the fold keeps until `get` turns them into framebuffer pixels at the scale of the window then, since the pixel density cap changes that scale without a layout. A fold whose region has an area hides what lies under it, and a fold that is half opened or hides its region separates the window.
void Fold::refresh(UIView* view) {
    if (@available(iOS 27.1, *)) {
        fold = std::nullopt;
        for (UIViewReservedRegion* region in [view reservedRegionsOfKind:UIViewReservedRegionKind.divisionRegionKind]) {
            if (!region.active) {
                continue;
            }

            const CGRect frame = region.frame;
            const math::Rect2D bounds{static_cast<float>(frame.origin.x), static_cast<float>(frame.origin.y), static_cast<float>(frame.size.width), static_cast<float>(frame.size.height)};
            const bool occluding = frame.size.width > 0.0 && frame.size.height > 0.0;
            fold = platform::Fold{.bounds = bounds, .axis = frame.size.height >= frame.size.width ? platform::Fold::Axis::Vertical : platform::Fold::Axis::Horizontal, .state = halfOpened ? platform::Fold::State::HalfOpened : platform::Fold::State::Flat, .separating = halfOpened || occluding, .occluding = occluding};
            return;
        }
    }
}

std::optional<platform::Fold> Fold::get() const noexcept {
    if (!fold) {
        return std::nullopt;
    }

    platform::Fold scaled = *fold;
    const float scale = NativeWindow::getScale();
    scaled.bounds = {fold->bounds.x * scale, fold->bounds.y * scale, fold->bounds.width * scale, fold->bounds.height * scale};
    return scaled;
}

} // namespace haylen::platform::apple
#endif
