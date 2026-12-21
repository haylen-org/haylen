#include "ui/components/inputs/Stepper.hpp"

#include <algorithm>
#include <optional>
#include <utility>

#include <imgui.h>
#include <imgui_internal.h>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/PaintLayer.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void Stepper::describe(KindBuilder<Stepper>& builder) {
    const Invalidation measured = Invalidation::kLayout | Invalidation::kAccessibility;
    const core::TypeDescriptor::Flags animated{.animate = true, .inspect = true};
    builder.name("Stepper").parts({"surface", "arrow", "label"}).event<Changed>().event<Picked>();
    builder.property<&Stepper::value>("value", {.invalidation = measured, .flags = animated, .player = true});
    builder.property<&Stepper::minimum>("min", {.invalidation = measured, .flags = animated});
    builder.property<&Stepper::maximum>("max", {.invalidation = measured, .flags = animated});
    builder.property<&Stepper::increment>("step", {.invalidation = measured, .flags = animated});
    builder.property<&Stepper::decimals>("decimals", {.invalidation = measured, .minimum = 0, .maximum = Typography::kMaxDecimals, .flags = {.inspect = true}});
    builder.property<&Stepper::wrap>("wrap", {.invalidation = Invalidation::kLayout, .flags = {.inspect = true}});
    builder.custom<&Stepper::readItems, &Stepper::writeItems>("items", {.invalidation = measured});
    builder.property<&Stepper::selected>("selected", {.invalidation = Invalidation::kPaint | Invalidation::kAccessibility, .flags = {.inspect = true}, .player = true});
}

void Stepper::readItems(PropertyReader& reader, std::string_view name, Invalidation what) {
    ChoiceItem::readList(reader, name, what, items);
}

core::Json Stepper::writeItems(std::string_view) const {
    return ChoiceItem::writeList(items);
}

void Stepper::completeProperties(const PropertyReader& reader) {
    if (minimum > maximum) {
        reader.fail("min", "must not be greater than \"max\"");
    }

    if (!(increment > 0.0)) {
        reader.fail("step", "must be greater than zero");
    }

    value = std::clamp(value, minimum, maximum);

    // An option stepper always shows an option, the first one that can be picked unless another is selected.
    if (!items.empty() && ChoiceItem::indexOf(items, selected) < 0) {
        const auto enabled = std::ranges::find_if(items, [](const ChoiceItem& item) { return item.enabled; });
        selected = enabled != items.end() ? enabled->id : items.front().id;
    }
}

math::Vec2 Stepper::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    float widest = 0.0F;
    if (items.empty()) {
        std::string& lowest = context.getFrameText();
        Typography::appendNumber(lowest, minimum, decimals);
        std::string& highest = context.getFrameText();
        Typography::appendNumber(highest, maximum, decimals);
        widest = std::max(Typography::measure(context, Theme::Font::Body, lowest).x, Typography::measure(context, Theme::Font::Body, highest).x);
    }

    for (const ChoiceItem& item : items) {
        widest = std::max(widest, Typography::measure(context, Theme::Font::Body, context.getText(item.text)).x);
    }

    const float height = context.getMetric(Theme::Metric::ControlHeight);
    reportBaseline(Widgets::getAlignedBaseline(context, Theme::Font::Body, height));
    return {std::min(constraints.getAvailableWidth(), widest + height * 2.0F + context.getMetric(Theme::Metric::ControlPaddingX) * 2.0F), height};
}

void Stepper::render(Context& context, const math::Rect2D& bounds) {
    const float radius = context.getMetric(Theme::Metric::ControlRadius);
    const Arrows arrows = placeArrows(context, bounds);

    // The arrows enter the pointer after the value, so they lie over it and win the pointer where they cover, even at the end of the range, and only the whole control takes the focus.
    const Widgets::Interaction body = Widgets::interact(context, getBounds(), radius, "##value");
    int stepped = 0;
    for (const auto& [area, direction] : {std::pair{arrows.previous, -1}, std::pair{arrows.next, 1}}) {
        context.pushId(direction);
        const Widgets::Interaction arrow = Widgets::interact(context, area, radius, "##arrow", ImGuiButtonFlags_NoNavFocus);
        context.popId();

        InteractionState& kept = direction < 0 ? previousState : nextState;
        kept = arrow.state;
        if (arrow.clicked) {
            stepped = direction;
        }
    }

    if (takeFocusRequest()) {
        Widgets::focusItem(context, body.id, body.bounds);
    }

    if (const std::optional<FocusDirection> direction = takeFocusDirection(context)) {
        stepped = Widgets::getStep(context, *direction);
    }

    if (stepped != 0 && canStep(stepped)) {
        step(context, stepped);
    } else if (body.clicked) {
        // Accept and a tap on the value move on to the next value and start over after the last one.
        const bool wrapped = std::exchange(wrap, true);
        step(context, 1);
        wrap = wrapped;
    }
}

// The hover of the arrows lies between the surface and the arrows.
void Stepper::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D& content = paintContext.getContent();
    const float side = content.height;
    const Arrows arrows = placeArrows(context, content);
    Surfaces::draw(painter, context, Theme::Surface::Field, paintContext.getBounds(), context.getColor(Theme::Color::Raised), context.getColor(Theme::Color::Border));
    painter.drawLayer(PaintLayer::Highlight);

    for (const auto& [area, direction] : {std::pair{arrows.previous, -1}, std::pair{arrows.next, 1}}) {
        const math::Color color = context.getColor(canStep(direction) ? Theme::Color::TextMuted : Theme::Color::TextDisabled);
        Widgets::arrow(painter, context, area.getCenter(), side * 0.28F, Widgets::mirror(context, direction < 0 ? ImGuiDir_Left : ImGuiDir_Right), color);
    }

    const math::Rect2D shownArea{content.x + side, content.y, std::max(0.0F, content.width - side * 2.0F), content.height};
    Typography::drawAligned(painter, context, Theme::Font::Body, shownArea, context.getColor(Theme::Color::Text), getShownText(context), Alignment::Center);
}

// An arrow that can step fills under the pointer.
void Stepper::paintHighlight(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const float radius = context.getMetric(Theme::Metric::ControlRadius);
    const Arrows arrows = placeArrows(context, paintContext.getContent());
    for (const auto& [area, direction] : {std::pair{arrows.previous, -1}, std::pair{arrows.next, 1}}) {
        const InteractionState& state = direction < 0 ? previousState : nextState;
        if (!state.has(InteractionState::State::Hovered) || !canStep(direction)) {
            continue;
        }

        const bool pressed = state.has(InteractionState::State::Pressed);
        Surfaces::fill(painter, area, context.getColor(pressed ? Theme::Color::Pressed : Theme::Color::Hover), radius);
    }
}

Stepper::Arrows Stepper::placeArrows(const Context& context, const math::Rect2D& bounds) {
    const float side = bounds.height;
    const math::Rect2D previous = context.mirror({bounds.x, bounds.y, side, side}, bounds);
    const math::Rect2D next = context.mirror({bounds.getRight() - side, bounds.y, side, side}, bounds);
    return {.previous = previous, .next = next};
}

std::string_view Stepper::getShownText(Context& context) const {
    if (items.empty()) {
        std::string& shown = context.getFrameText();
        Typography::appendNumber(shown, value, decimals);
        return shown;
    }

    return context.getText(items[static_cast<std::size_t>(ChoiceItem::indexOf(items, selected))].text);
}

bool Stepper::canStep(int direction) const {
    if (wrap) {
        return items.empty() ? minimum < maximum : std::ranges::count_if(items, [](const ChoiceItem& item) { return item.enabled; }) > 1;
    }

    if (items.empty()) {
        return direction < 0 ? value > minimum : value < maximum;
    }

    const int index = ChoiceItem::indexOf(items, selected);
    for (int other = index + direction; other >= 0 && other < static_cast<int>(items.size()); other += direction) {
        if (items[static_cast<std::size_t>(other)].enabled) {
            return true;
        }
    }

    return false;
}

void Stepper::step(Context& context, int direction) {
    if (items.empty()) {
        double next = value + increment * direction;
        if (next > maximum + increment * 1e-9) {
            next = wrap && value >= maximum ? minimum : maximum;
        } else if (next < minimum - increment * 1e-9) {
            next = wrap && value <= minimum ? maximum : minimum;
        }

        next = std::clamp(next, minimum, maximum);
        if (next != value) {
            value = next;
            invalidatePaint();
            context.playSound(Theme::Sound::Step);
            context.emit(*this, Changed{.value = value});
        }

        return;
    }

    const auto count = static_cast<int>(items.size());
    int index = ChoiceItem::indexOf(items, selected);
    for (int tried = 1; tried < count; ++tried) {
        const int other = index + direction * tried;
        if (!wrap && (other < 0 || other >= count)) {
            return;
        }

        const ChoiceItem& item = items[static_cast<std::size_t>((other % count + count) % count)];
        if (item.enabled) {
            selected = item.id;
            invalidatePaint();
            context.playSound(Theme::Sound::Step);
            context.emit(*this, Picked{.value = selected});
            return;
        }
    }
}

bool Stepper::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Slider;
    if (items.empty()) {
        Typography::appendNumber(element.value, value, decimals);
    } else if (const int index = ChoiceItem::indexOf(items, selected); index >= 0) {
        element.value.assign(context.getText(items[static_cast<std::size_t>(index)].text));
    }

    element.actions = platform::AccessibilityElement::Increment | platform::AccessibilityElement::Decrement;
    return true;
}

} // namespace haylen::ui
