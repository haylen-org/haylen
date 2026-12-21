#include "ui/components/containers/SafeArea.hpp"

#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"

namespace haylen::ui {

math::Vec2 SafeArea::measureContent(LayoutContext& layout, const Constraints& constraints) {
    auto visible = getLayoutChildren();
    return visible.empty() ? math::Vec2{} : visible.front()->measure(layout, Constraints::forWidth(constraints.getAvailableWidth()));
}

void SafeArea::arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) {
    if (auto visible = getLayoutChildren(); !visible.empty()) {
        visible.front()->arrange(layout, bounds.intersection(layout.getContext().getBackend().getLiftedSafeRect()));
    }
}

void SafeArea::render(Context& context, const math::Rect2D&) {
    drawChildren(context);
}

} // namespace haylen::ui
