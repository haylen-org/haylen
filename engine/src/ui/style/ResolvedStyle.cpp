#include "haylen/ui/style/ResolvedStyle.hpp"

namespace haylen::ui {

// A border paints where a side has width and a color or the gradient of the border shows on it.
bool ResolvedStyle::Part::isPainted() const noexcept {
    bool bordered = false;
    for (const graphics2d::Box2D::Side& side : box.border.sides) {
        bordered = bordered || (side.width > 0.0F && (side.color.a > 0.0F || box.border.gradient.has_value()));
    }

    const bool background = box.background.color.a > 0.0F || box.background.gradient.has_value() || image != nullptr;
    const bool outlined = box.outline.width > 0.0F && box.outline.color.a > 0.0F;
    return background || bordered || outlined || !box.shadows.empty();
}

} // namespace haylen::ui
