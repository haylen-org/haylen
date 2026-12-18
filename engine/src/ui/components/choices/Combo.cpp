#include "ui/components/choices/Combo.hpp"

#include <algorithm>
#include <optional>
#include <string>

#include <imgui.h>

#include "haylen/math/Insets.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"
#include "ui/components/ChoiceItem.hpp"
#include "ui/components/PopupList.hpp"

namespace haylen::ui {

void Combo::describe(KindBuilder<Combo>& builder) {
    const Invalidation measured = Invalidation::kLayout | Invalidation::kAccessibility;
    builder.name("Combo").parts({"field", "arrow", "item"}).states({"open"}).event<Changed>();
    builder.custom<&Combo::readItems, &Combo::writeItems>("items", {.invalidation = measured});
    builder.property<&Combo::selected>("selected", {.invalidation = Invalidation::kPaint | Invalidation::kAccessibility, .flags = {.inspect = true}, .player = true});
    builder.property<&Combo::placeholder>("placeholder", {.invalidation = measured});
}

void Combo::readItems(PropertyReader& reader, std::string_view name, Invalidation what) {
    ChoiceItem::readList(reader, name, what, items);
}

core::Json Combo::writeItems(std::string_view) const {
    return ChoiceItem::writeList(items);
}

// The field is as wide as its longest text, and its shown text draws on one line centered inside the padding of the field.
math::Vec2 Combo::measureContent(LayoutContext& layout, const Constraints&) {
    Context& context = layout.getContext();
    float widest = Typography::measure(context, Theme::Font::Body, context.getText(placeholder)).x;
    for (const ChoiceItem& item : items) {
        widest = std::max(widest, Typography::measure(context, Theme::Font::Body, context.getText(item.text)).x);
    }

    const float height = context.getMetric(Theme::Metric::ControlHeight);
    const math::Insets padding = Surfaces::getPadding(context, Theme::Surface::Field);
    reportBaseline(padding.top + Widgets::getAlignedBaseline(context, Theme::Font::Body, height - padding.getVertical()));
    return {widest + context.getMetric(Theme::Metric::ControlPaddingX) * 2.0F + height * 0.5F, height};
}

void Combo::render(Context& context, const math::Rect&) {
    const math::Rect& box = getBounds();
    const Widgets::Interaction state = Widgets::interact(context, box, context.getMetric(Theme::Metric::ControlRadius), "##combo");

    if (takeFocusRequest()) {
        Widgets::focusItem(context, state.id, state.bounds);
    }

    const bool open = ImGui::IsPopupOpen("##list");
    if (open != listOpen) {
        listOpen = open;
        invalidateHighlight();
    }

    if (state.clicked) {
        context.playSound(Theme::Sound::Press);
        ImGui::OpenPopup("##list");
    }

    if (const std::optional<std::string> picked = PopupList::draw(context, popup, "##list", items, selected, box, box.width); picked && *picked != selected) {
        selected = *picked;
        invalidatePaint();
        context.playSound(Theme::Sound::Toggle);
        context.emit(*this, Changed{.value = selected});
    }
}

void Combo::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect& content = paintContext.getContent();
    const int index = ChoiceItem::indexOf(items, selected);
    const bool empty = index < 0;
    const std::string_view shown = empty ? context.getText(placeholder) : context.getText(items[static_cast<std::size_t>(index)].text);
    const float padding = context.getMetric(Theme::Metric::ControlPaddingX) * 0.5F;
    const float chevron = content.height * 0.5F;
    const math::Rect inner = content.inset(Surfaces::getPadding(context, Theme::Surface::Field));
    Typography::drawAligned(painter, context, Theme::Font::Body, context.mirror({inner.x + padding, inner.y, inner.width - padding * 2.0F - chevron, inner.height}, inner), context.getColor(empty ? Theme::Color::TextMuted : Theme::Color::Text), shown, Alignment::Start);
    const math::Vec2 center = context.mirror({inner.getRight() - padding - chevron, inner.y, chevron, inner.height}, inner).getCenter();
    Widgets::arrow(painter, context, center, chevron * 0.5F, ImGuiDir_Down, context.getColor(Theme::Color::TextMuted));
}

// The field follows the pointer and whether its list is open, so it paints as the highlight under the text.
void Combo::paintHighlight(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const bool hovering = getInteraction().has(InteractionState::State::Hovered);
    const Theme::Surface surface = listOpen ? Theme::Surface::FieldFocused : Theme::Surface::Field;
    Surfaces::draw(painter, context, surface, paintContext.getBounds(), context.getColor(hovering ? Theme::Color::BorderStrong : Theme::Color::Raised), context.getColor(listOpen ? Theme::Color::Focus : Theme::Color::Border));
}

bool Combo::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::ComboBox;
    const int index = ChoiceItem::indexOf(items, selected);
    element.value.assign(index >= 0 ? context.getText(items[static_cast<std::size_t>(index)].text) : context.getText(placeholder));
    element.actions = platform::AccessibilityElement::Activate;
    return true;
}

} // namespace haylen::ui
