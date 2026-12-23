#include "ui/components/indicators/Image.hpp"

#include <algorithm>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void Image::describe(KindBuilder<Image>& builder) {
    const core::TypeDescriptor::Flags animated{.animate = true, .inspect = true};
    builder.name("Image");
    builder.property<&Image::image>("image", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility, .flags = {.inspect = true}});
    builder.choice<&Image::fit>("fit", {.invalidation = Invalidation::kLayout, .flags = {.inspect = true}});
    builder.property<&Image::scale>("scale", {.invalidation = Invalidation::kLayout, .minimum = 0.0, .maximum = 64.0, .flags = animated});
    builder.property<&Image::tint>("tint", {.invalidation = Invalidation::kPaint, .flags = animated});
    builder.property<&Image::radius>("radius", {.invalidation = Invalidation::kPaint, .minimum = 0.0, .maximum = 4096.0, .flags = animated});
}

math::Vec2 Image::measureContent(LayoutContext& layout, const Constraints&) {
    Context& context = layout.getContext();
    return context.getImageSize(image) * scale;
}

void Image::render(Context&, const math::Rect2D&) {}

void Image::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    const math::Vec2 natural = context.getImageSize(image);
    if (natural.x <= 0.0F || natural.y <= 0.0F || bounds.width <= 0.0F || bounds.height <= 0.0F) {
        return;
    }

    if (fit == Fit::Fill) {
        painter.drawImage(context.getImage(image, bounds.getSize()), bounds, tint, {}, radius);
        return;
    }

    if (fit == Fit::Cover) {
        Widgets::paintCover(painter, context, image, bounds, tint, radius);
        return;
    }

    const math::Vec2 shown = natural * std::min(bounds.width / natural.x, bounds.height / natural.y);
    painter.drawImage(context.getImage(image, shown), {bounds.getCenter().x - shown.x * 0.5F, bounds.getCenter().y - shown.y * 0.5F, shown.x, shown.y}, tint, {}, radius);
}

// An image is decorative until the app gives it a label.
bool Image::describeAccessibility(Context&, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Image;
    return false;
}

} // namespace haylen::ui
