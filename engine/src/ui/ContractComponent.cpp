#include "ui/ContractComponent.hpp"

#include "haylen/ui/paint/PaintContext.hpp"
#include "ui/ContractPainter.hpp"

namespace haylen::ui {

ContractComponent::~ContractComponent() {
    kind.destroy(object);
}

// A side that the layout leaves open reaches the kind as a negative length, as the contract describes.
math::Vec2 ContractComponent::measureContent(LayoutContext&, const Constraints& constraints) {
    const float width = constraints.isWidthBounded() ? constraints.getAvailableWidth() : -1.0F;
    const float height = constraints.isHeightBounded() ? constraints.getAvailableHeight() : -1.0F;
    return kind.measure(object, {width, height});
}

void ContractComponent::arrangeContent(LayoutContext&, const math::Rect2D& content) {
    kind.arrange(object, content);
}

void ContractComponent::render(Context&, const math::Rect2D&) {}

void ContractComponent::paint(PaintContext& paintContext, Painter& painter) {
    ContractPainter drawing(painter, paintContext.getContext());
    kind.paint(object, drawing.getClient(), paintContext.getContent());
}

} // namespace haylen::ui
