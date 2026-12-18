#include "ui/components/inputs/ColorField.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <string>

#include <imgui.h>
#include <imgui_internal.h>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/ImGuiConverter.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void ColorField::describe(KindBuilder<ColorField>& builder) {
    builder.name("ColorField").parts({"surface", "swatch", "text"}).event<Changed>();
    builder.property<&ColorField::value>("value", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility, .flags = {.animate = true, .inspect = true}, .player = true});
    builder.property<&ColorField::alpha>("alpha", {.invalidation = Invalidation::kPaint, .flags = {.inspect = true}});
}

math::Vec2 ColorField::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const float height = context.getMetric(Theme::Metric::ControlHeight);
    reportBaseline(Widgets::getAlignedBaseline(context, Theme::Font::Monospace, height));
    return {std::min(constraints.getAvailableWidth(), 280.0F), height};
}

void ColorField::render(Context& context, const math::Rect&) {
    const math::Rect& field = getBounds();
    const Widgets::Interaction state = Widgets::interact(context, field, context.getMetric(Theme::Metric::ControlRadius), "##color");

    if (takeFocusRequest()) {
        Widgets::focusItem(context, state.id, state.bounds);
    }

    if (state.clicked) {
        ImGui::OpenPopup("##picker");
    }

    if (!ImGui::IsPopupOpen("##picker")) {
        return;
    }

    if (const std::optional<math::Rect> box = popup.begin(context, "##picker", ImGuiWindowFlags_None, context.getMetric(Theme::Metric::PanelPadding), {kPickerWidth, pickerHeight}, field, kPickerWidth)) {
        std::array<float, 4> channels{value.r, value.g, value.b, value.a};
        const ImGuiColorEditFlags flags = ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_NoSmallPreview | (alpha ? ImGuiColorEditFlags_AlphaBar : ImGuiColorEditFlags_NoAlpha);
        ImGui::SetCursorScreenPos(ImGuiConverter::toImVec2(box->getMin()));
        ImGui::SetNextItemWidth(kPickerWidth);

        if (ImGui::ColorPicker4("##pick", channels.data(), flags)) {
            value = {channels[0], channels[1], channels[2], alpha ? channels[3] : 1.0F};
            invalidatePaint();
            context.emit(*this, Changed{.value = value.toHex()});
        }

        pickerHeight = ImGui::GetItemRectSize().y;

        if (GImGui->ActiveId != 0 && GImGui->ActiveIdWindow == ImGui::GetCurrentWindow()) {
            context.keepDrag(GImGui->ActiveId);
        }

        popup.end(context);
    }
}

// The swatch and the color in text paint over the field, whose fill follows the pointer and paints as the highlight.
void ColorField::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect& content = paintContext.getContent();
    const float padding = context.getMetric(Theme::Metric::ControlPaddingY);
    const math::Rect swatch = context.mirror({content.x + padding, content.y + padding, content.height - padding * 2.0F, content.height - padding * 2.0F}, content);
    const float radius = context.getMetric(Theme::Metric::ControlRadius) * 0.5F;
    painter.drawShape({.bounds = swatch, .radii = {radius, radius, radius, radius}, .color = value, .borderWidth = 1.0F, .borderColor = context.getColor(Theme::Color::BorderStrong)});

    // A field without opacity writes the color as "#RRGGBB", since its opacity is always full.
    std::string& text = context.getFrameText();
    text = value.toHex();
    if (!alpha) {
        text.erase(1, 2);
    }

    const math::Rect textBounds = context.mirror(math::Rect::fromMinMax({content.x + content.height, content.y}, {content.getRight() - padding, content.getBottom()}), content);
    Typography::drawAligned(painter, context, Theme::Font::Monospace, textBounds, context.getColor(Theme::Color::Text), text, Alignment::Start);
}

void ColorField::paintHighlight(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const bool hovering = getInteraction().has(InteractionState::State::Hovered);
    Surfaces::draw(painter, context, Theme::Surface::Field, paintContext.getBounds(), context.getColor(hovering ? Theme::Color::BorderStrong : Theme::Color::Raised), context.getColor(Theme::Color::Border));
}

bool ColorField::describeAccessibility(Context&, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Button;
    element.actions = platform::AccessibilityElement::Activate;
    return true;
}

} // namespace haylen::ui
