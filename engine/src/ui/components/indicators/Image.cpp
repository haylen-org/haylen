#include "ui/components/indicators/Image.hpp"

#include <algorithm>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"

namespace haylen::ui {

void Image::describe(KindBuilder<Image>& builder) {
    const core::TypeDescriptor::Flags animated{.animate = true, .inspect = true};
    builder.name("Image");
    builder.property<&Image::image>("image", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility, .flags = {.inspect = true}});
    builder.choice<kFits, &Image::fit>("fit", {.invalidation = Invalidation::kLayout, .flags = {.inspect = true}});
    builder.property<&Image::scale>("scale", {.invalidation = Invalidation::kLayout, .minimum = 0.0, .maximum = 64.0, .flags = animated});
    builder.property<&Image::tint>("tint", {.invalidation = Invalidation::kPaint, .flags = animated});
    builder.property<&Image::radius>("radius", {.invalidation = Invalidation::kPaint, .minimum = 0.0, .maximum = 4096.0, .flags = animated});
}

math::Vec2 Image::measureContent(LayoutContext& layout, const Constraints&) {
    Context& context = layout.getContext();
    return context.getImageSize(image) * scale;
}

void Image::render(Context&, const math::Rect&) {}

void Image::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect& bounds = paintContext.getContent();
    const math::Vec2 natural = context.getImageSize(image);
    if (natural.x <= 0.0F || natural.y <= 0.0F || bounds.width <= 0.0F || bounds.height <= 0.0F) {
        return;
    }

    if (fit == Fit::Fill) {
        painter.drawImage(context.getImage(image, bounds.getSize()), bounds, tint, {}, radius);
        return;
    }

    // The fit `contain` shows the whole picture inside the bounds, and `cover` fills them and crops what spills over.
    const float factor = fit == Fit::Contain ? std::min(bounds.width / natural.x, bounds.height / natural.y) : std::max(bounds.width / natural.x, bounds.height / natural.y);
    const math::Vec2 shown = natural * factor;
    const graphics::Texture texture = context.getImage(image, shown);
    if (fit == Fit::Contain) {
        painter.drawImage(texture, {bounds.getCenter().x - shown.x * 0.5F, bounds.getCenter().y - shown.y * 0.5F, shown.x, shown.y}, tint, {}, radius);
        return;
    }

    if (!texture.isValid()) {
        return;
    }

    const math::Vec2 pixels{texture.getSize().x / natural.x, texture.getSize().y / natural.y};
    const math::Vec2 visible{bounds.width / factor, bounds.height / factor};
    painter.drawImage(texture, bounds, tint, {(natural.x - visible.x) * 0.5F * pixels.x, (natural.y - visible.y) * 0.5F * pixels.y, visible.x * pixels.x, visible.y * pixels.y}, radius);
}

// An image is decorative until the app gives it a label.
bool Image::describeAccessibility(Context&, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Image;
    return false;
}

} // namespace haylen::ui
