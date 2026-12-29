#include "ui/components/choices/RadioGroup.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Widgets.hpp"
#include "ui/components/ChoiceItem.hpp"

namespace haylen::ui {

void RadioGroup::describe(KindBuilder<RadioGroup>& builder) {
    const Invalidation measured = Invalidation::kLayout | Invalidation::kAccessibility;
    builder.name("RadioGroup").parts({"option", "label"}).event<Changed>();
    builder.custom<&RadioGroup::readItems, &RadioGroup::writeItems>("items", {.invalidation = measured});
    builder.property<&RadioGroup::selected>("selected", {.invalidation = Invalidation::kPaint | Invalidation::kAccessibility, .flags = {.inspect = true}, .player = true});
    builder.property<&RadioGroup::horizontal>("horizontal", {.invalidation = Invalidation::kLayout, .flags = {.inspect = true}});
}

void RadioGroup::readItems(PropertyReader& reader, std::string_view name, Invalidation what) {
    ChoiceItem::readList(reader, name, what, items);
}

core::Json RadioGroup::writeItems(std::string_view) const {
    return ChoiceItem::writeList(items);
}

// The options of a vertical group take the width of the group, and those of a horizontal group stand side by side and go on in the next line where the group has no more room. A label wraps only in an option as wide as the group.
math::Vec2 RadioGroup::placeOptions(Context& context, float width) {
    const float spacing = context.getMetric(Theme::Metric::ItemSpacing);
    math::Vec2 size;
    math::Vec2 cursor;
    places.clear();
    for (const ChoiceItem& item : items) {
        const std::string_view text = context.getText(item.text);
        math::Vec2 option = Widgets::measureChoice(context, text, horizontal ? Constraints::kUnbounded : width);
        if (horizontal && option.x > width) {
            option = {width, Widgets::measureChoice(context, text, width).y};
        }

        const bool follows = horizontal && !places.empty() && cursor.x + option.x <= width + kLineSlack;
        if (!follows) {
            cursor = {0.0F, size.y};
        }

        places.push_back({cursor.x, cursor.y, option.x, option.y});
        size = {std::max(size.x, cursor.x + option.x), std::max(size.y, cursor.y + option.y)};
        cursor.x += option.x + spacing;
    }

    return size;
}

math::Rect2D RadioGroup::getPlace(const Context& context, const math::Rect2D& bounds, std::size_t index) const noexcept {
    const math::Rect2D& place = places[index];
    return context.mirror({bounds.x + place.x, bounds.y + place.y, horizontal ? place.width : bounds.width, place.height}, bounds);
}

// The group reports the baseline of its first option as it draws at the width the group measures.
math::Vec2 RadioGroup::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const math::Vec2 size = placeOptions(context, constraints.getAvailableWidth());
    if (items.empty()) {
        return size;
    }

    const math::Vec2 first{horizontal ? places.front().width : size.x, places.front().height};
    if (const std::optional<float> firstLine = Widgets::getChoiceBaseline(context, first, context.getText(items.front().text))) {
        reportBaseline(*firstLine);
    }

    return size;
}

void RadioGroup::render(Context& context, const math::Rect2D& bounds) {
    placeOptions(context, bounds.width);
    optionStates.resize(items.size());

    // The focus goes to the selected option, or to the first option that can be picked.
    const std::string focused = takeFocusRequest() ? getFocusTarget() : std::string();
    for (std::size_t index = 0; index < items.size(); ++index) {
        const ChoiceItem& item = items[index];
        const std::string_view text = context.getText(item.text);
        const math::Rect2D option = getPlace(context, bounds, index);
        context.pushId(item.id.c_str());
        context.beginDisabled(!item.enabled);
        const Widgets::Interaction state = Widgets::interact(context, option, context.getMetric(Theme::Metric::ControlRadius), "##option");
        optionStates[index] = state.state;
        context.nameItem(item.id, option);
        context.getAccessibility().addPart(context, state.id, option, platform::AccessibilityElement::Role::RadioButton, text, (item.id == selected ? platform::AccessibilityElement::Checked : 0) | (item.enabled ? 0 : platform::AccessibilityElement::Disabled));

        if (!focused.empty() && item.id == focused) {
            Widgets::focusItem(context, state.id, state.bounds);
        }

        context.endDisabled();
        context.popId();

        if (state.clicked && item.id != selected) {
            selected = item.id;
            invalidateHighlight();
            context.playSound(Theme::Sound::Toggle);
            context.emit(*this, Changed{.selected = item.id});
        }
    }
}

void RadioGroup::paint(PaintContext& paintContext, Painter& painter) {
    paintOptions(paintContext, painter, false);
}

// The circles follow the pointer over each option, so they paint as the highlight under the labels.
void RadioGroup::paintHighlight(PaintContext& paintContext, Painter& painter) {
    paintOptions(paintContext, painter, true);
}

// The options lie where `render` placed them, and an option that cannot be picked fades by the disabled opacity of the theme.
void RadioGroup::paintOptions(PaintContext& paintContext, Painter& painter, bool marks) {
    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    const float mark = context.getMetric(Theme::Metric::ChoiceSize);
    for (std::size_t index = 0; index < places.size(); ++index) {
        const ChoiceItem& item = items[index];
        const std::string_view text = context.getText(item.text);
        const math::Rect2D option = getPlace(context, bounds, index);
        if (!item.enabled) {
            painter.pushOpacity(context.getMetric(Theme::Metric::DisabledOpacity));
        }

        if (marks) {
            const InteractionState state = index < optionStates.size() ? optionStates[index] : InteractionState{};
            Widgets::paintRadioMark(painter, context, option, item.id == selected, state);
        } else {
            Widgets::paintChoiceLabel(painter, context, option, mark, text);
        }

        if (!item.enabled) {
            painter.popOpacity();
        }
    }
}

std::string RadioGroup::getFocusTarget() const {
    if (const int index = ChoiceItem::indexOf(items, selected); index >= 0 && items[static_cast<std::size_t>(index)].enabled) {
        return selected;
    }

    const auto enabled = std::ranges::find_if(items, [](const ChoiceItem& item) { return item.enabled; });
    return enabled != items.end() ? enabled->id : std::string();
}

bool RadioGroup::describeAccessibility(Context&, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::RadioGroup;
    return true;
}

} // namespace haylen::ui
