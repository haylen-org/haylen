#include "ui/components/choices/Combo.hpp"

#include <algorithm>
#include <optional>
#include <string>

#include <imgui.h>

#include "haylen/math/Insets.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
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

void Combo::render(Context& context, const math::Rect& bounds) {
    const Widgets::Interaction state = Widgets::interact(context, bounds, context.getMetric(Theme::Metric::ControlRadius), "##combo");

    if (takeFocusRequest()) {
        Widgets::focusItem(context);
    }

    const bool open = ImGui::IsPopupOpen("##list");
    Surfaces::draw(context, open ? Theme::Surface::FieldFocused : Theme::Surface::Field, bounds, context.getColor(state.isHovered() ? Theme::Color::BorderStrong : Theme::Color::Raised), context.getColor(open ? Theme::Color::Focus : Theme::Color::Border));

    const int index = ChoiceItem::indexOf(items, selected);
    const bool empty = index < 0;
    const std::string_view shown = empty ? context.getText(placeholder) : context.getText(items[static_cast<std::size_t>(index)].text);
    const float padding = context.getMetric(Theme::Metric::ControlPaddingX) * 0.5F;
    const float chevron = bounds.height * 0.5F;
    const math::Rect inner = bounds.inset(Surfaces::getPadding(context, Theme::Surface::Field));
    Typography::drawAligned(context, Theme::Font::Body, context.mirror({inner.x + padding, inner.y, inner.width - padding * 2.0F - chevron, inner.height}, inner), context.getColor(empty ? Theme::Color::TextMuted : Theme::Color::Text), shown, Alignment::Start);
    const math::Vec2 center = context.mirror({inner.getRight() - padding - chevron, inner.y, chevron, inner.height}, inner).getCenter();
    Widgets::arrow(context, center, chevron * 0.5F, ImGuiDir_Down, context.getColor(Theme::Color::TextMuted));

    if (state.clicked) {
        context.playSound(Theme::Sound::Press);
        ImGui::OpenPopup("##list");
    }

    if (const std::optional<std::string> picked = PopupList::draw(context, popup, "##list", items, selected, bounds, bounds.width); picked && *picked != selected) {
        selected = *picked;
        context.playSound(Theme::Sound::Toggle);
        context.emit(*this, Changed{.value = selected});
    }
}

bool Combo::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::ComboBox;
    const int index = ChoiceItem::indexOf(items, selected);
    element.value.assign(index >= 0 ? context.getText(items[static_cast<std::size_t>(index)].text) : context.getText(placeholder));
    element.actions = platform::AccessibilityElement::Activate;
    return true;
}

} // namespace haylen::ui
