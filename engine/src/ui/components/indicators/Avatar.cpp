#include "ui/components/indicators/Avatar.hpp"

#include <algorithm>
#include <string>

#include "haylen/core/Utf8.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void Avatar::describe(KindBuilder<Avatar>& builder) {
    const Invalidation measured = Invalidation::kLayout | Invalidation::kAccessibility;
    builder.name("Avatar").parts({"surface", "image", "label"});
    builder.property<&Avatar::image>("image", {.invalidation = measured, .flags = {.inspect = true}});
    builder.property<&Avatar::name>("name", {.invalidation = measured});
    builder.property<&Avatar::size>("size", {.invalidation = Invalidation::kLayout, .minimum = 8.0, .maximum = 1024.0, .flags = {.inspect = true}});
}

math::Vec2 Avatar::measureContent(LayoutContext&, const Constraints&) {
    return {size, size};
}

void Avatar::render(Context&, const math::Rect2D&) {}

void Avatar::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    const float side = std::min(bounds.width, bounds.height);
    const math::Rect2D circle{bounds.getCenter().x - side * 0.5F, bounds.getCenter().y - side * 0.5F, side, side};
    if (!image.empty() && Widgets::paintCover(painter, context, image, circle, math::Color::white(), side * 0.5F)) {
        return;
    }

    Surfaces::fill(painter, circle, context.getColor(Theme::Color::AccentBackground), side * 0.5F);

    // The initials keep the size of their font while they fit the circle, and shrink to it in a small avatar or at a large text size, so none of them is cut.
    const std::string initials = getInitials(context.getText(name));
    text::Style style = Typography::getStyle(context, Theme::Font::Button);
    style.color = context.getColor(Theme::Color::AccentText);
    math::Vec2 taken = Typography::layout(context, Theme::Font::Button, initials, style)->size;
    const float fit = std::min(side * kInitialsShare / std::max(taken.x, 1.0F), side / std::max(taken.y, 1.0F));
    if (fit < 1.0F) {
        style.size *= fit;
        taken = Typography::layout(context, Theme::Font::Button, initials, style)->size;
    }

    Typography::drawLayout(painter, context, Theme::Font::Button, initials, style, circle.getCenter() - taken * 0.5F);
}

std::string Avatar::getInitials(std::string_view fullName) {
    std::string letters;
    bool start = true;
    std::size_t offset = 0;
    while (offset < fullName.size() && core::Utf8::countCodePoints(letters) < 2) {
        const char32_t character = core::Utf8::decode(fullName, offset);
        if (character == U' ') {
            start = true;
        } else if (start) {
            core::Utf8::append(letters, character);
            start = false;
        }
    }

    return letters;
}

bool Avatar::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Image;
    element.label.assign(context.getText(name));
    return !element.label.empty();
}

} // namespace haylen::ui
