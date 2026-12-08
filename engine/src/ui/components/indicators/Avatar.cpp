#include "ui/components/indicators/Avatar.hpp"

#include <algorithm>
#include <string>

#include <imgui.h>

#include "haylen/core/Utf8.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/ImGuiConverter.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "ui/Typography.hpp"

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

void Avatar::render(Context& context, const math::Rect& bounds) {
    const float side = std::min(bounds.width, bounds.height);
    const math::Rect circle{bounds.getCenter().x - side * 0.5F, bounds.getCenter().y - side * 0.5F, side, side};
    ImDrawList& list = *ImGui::GetWindowDrawList();
    const graphics::Texture texture = image.empty() ? graphics::Texture{} : context.getImage(image, circle.getSize());
    if (texture.isValid()) {
        list.AddImageRounded(context.getTextureReference(texture), ImGuiConverter::toImVec2(circle.getMin()), ImGuiConverter::toImVec2(circle.getMax()), {0.0F, 0.0F}, {1.0F, 1.0F}, ImGuiConverter::toImU32(math::Color::white()), side * 0.5F);
        return;
    }

    Surfaces::fill(context, circle, context.getColor(Theme::Color::AccentBackground), side * 0.5F);
    Typography::drawAligned(context, Theme::Font::Button, circle, context.getColor(Theme::Color::AccentText), getInitials(context.getText(name)), Alignment::Center);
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
