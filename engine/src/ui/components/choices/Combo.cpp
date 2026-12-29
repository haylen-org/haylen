#include "ui/components/choices/Combo.hpp"

#include <algorithm>
#include <optional>
#include <string>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"
#include "ui/components/ChoiceItem.hpp"
#include "ui/components/PopupField.hpp"
#include "ui/components/PopupList.hpp"

namespace haylen::ui {

void Combo::describe(KindBuilder<Combo>& builder) {
    const Invalidation measured = Invalidation::kLayout | Invalidation::kAccessibility;
    builder.name("Combo").parts({"field", "arrow", "item", "popup"}).states({"open"}).event<Changed>().event<Opened>().event<Closed>();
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

// The field is as wide as its longest text.
float Combo::measureLeastWidth(Context& context) {
    float widest = Typography::measure(context, Theme::Font::Body, context.getText(placeholder)).x;
    for (const ChoiceItem& item : items) {
        widest = std::max(widest, Typography::measure(context, Theme::Font::Body, context.getText(item.text)).x);
    }

    return PopupField::measure(context, widest).size.x;
}

math::Vec2 Combo::measureContent(LayoutContext& layout, const Constraints&) {
    Context& context = layout.getContext();
    const PopupField::Measure measured = PopupField::measure(context, 0.0F);
    reportBaseline(measured.baseline);
    return {measureLeastWidth(context), measured.size.y};
}

void Combo::render(Context& context, const math::Rect2D&) {
    const math::Rect2D& box = getBounds();
    const Widgets::Interaction state = Widgets::interact(context, box, context.getMetric(Theme::Metric::ControlRadius), "##combo");

    if (takeFocusRequest()) {
        Widgets::focusItem(context, state.id, state.bounds);
    }

    if (field.follow(context, popup)) {
        invalidateHighlight();
    }

    if (state.clicked) {
        PopupField::open(context, popup);
    }

    if (const std::optional<std::string> picked = PopupList::draw(context, popup, items, selected, box, box.width); picked && *picked != selected) {
        selected = *picked;
        invalidatePaint();
        context.playSound(Theme::Sound::Toggle);
        context.emit(*this, Changed{.selected = selected});
    }
}

void Combo::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const int index = ChoiceItem::indexOf(items, selected);
    const bool empty = index < 0;
    const std::string_view shown = empty ? context.getText(placeholder) : context.getText(items[static_cast<std::size_t>(index)].text);
    PopupField::paint(painter, context, paintContext.getContent(), shown, empty);
}

// The field follows the pointer and whether its list is open, so it paints as the highlight under the text.
void Combo::paintHighlight(PaintContext& paintContext, Painter& painter) {
    field.paintHighlight(painter, paintContext.getContext(), paintContext.getBounds(), getInteraction().has(InteractionState::State::Hovered));
}

bool Combo::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::ComboBox;
    const int index = ChoiceItem::indexOf(items, selected);
    element.value.assign(index >= 0 ? context.getText(items[static_cast<std::size_t>(index)].text) : context.getText(placeholder));
    element.actions = platform::AccessibilityElement::Activate;
    return true;
}

void Combo::writeDefaultStyle(Context& context, ComponentStyle& style) const {
    Component::writeDefaultStyle(context, style);
    Popup::writeDefaultStyle(context, style);
}

} // namespace haylen::ui
