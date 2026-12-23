#include "ui/components/containers/Stack.hpp"

#include <algorithm>
#include <cmath>

#include "haylen/math/Insets.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"

namespace haylen::ui {

void Stack::describe(KindBuilder<Stack>& builder) {
    builder.name("Stack");
    builder.property<&Stack::padding>("padding", {.invalidation = Invalidation::kLayout});
    builder.choice<&Stack::alignItems>("alignItems", {.invalidation = Invalidation::kLayout, .flags = {.inspect = true}});
}

math::Insets Stack::getContentPadding(Context& context) const {
    return getStylePadding() + padding.resolve(context.isRightToLeft());
}

math::Vec2 Stack::measureContent(LayoutContext& layout, const Constraints& constraints) {
    const float inner = std::max(0.0F, constraints.getAvailableWidth() - padding.getHorizontal());
    math::Vec2 size;
    for (Component* child : getLayoutChildren()) {
        size = math::Vec2::max(size, child->measure(layout, Constraints::forWidth(inner)));
    }

    return {size.x + padding.getHorizontal(), size.y + padding.getVertical()};
}

// Every child sits by its own alignment in both directions, or by `alignItems` when it sets none, and a stretched child stays within its size bounds. A stack shares no line among its children, so the alignment by baseline places a child at the start.
void Stack::arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) {
    Context& context = layout.getContext();
    const math::Rect2D inner = bounds.inset(padding.resolve(context.isRightToLeft()));
    for (Component* child : getLayoutChildren()) {
        const Alignment alignment = child->getCommon().align.value_or(alignItems.value_or(child->getAlignment()));
        if (alignment == Alignment::Stretch) {
            child->arrange(layout, {inner.x, inner.y, std::min(child->clampWidth(inner.width), inner.width), std::min(child->clampHeight(inner.height), inner.height)});
            continue;
        }

        const math::Vec2 fitted = math::Vec2::min(child->measure(layout, Constraints::forWidth(inner.width)), inner.getSize());
        child->arrange(layout, {std::floor(context.alignHorizontally(alignment, inner.x, inner.width, fitted.x)), std::floor(align(alignment, inner.y, inner.height, fitted.y)), fitted.x, fitted.y});
    }
}

void Stack::render(Context& context, const math::Rect2D&) {
    drawChildren(context);
}

} // namespace haylen::ui
