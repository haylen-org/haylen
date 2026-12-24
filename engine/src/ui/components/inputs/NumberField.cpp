#include "ui/components/inputs/NumberField.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <system_error>
#include <utility>

#include <fast_float/fast_float.h>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/PaintLayer.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"
#include "ui/components/NumberRange.hpp"
#include "ui/editing/EditableText.hpp"

namespace haylen::ui {

void NumberField::describe(KindBuilder<NumberField>& builder) {
    const Invalidation measured = Invalidation::kLayout | Invalidation::kAccessibility;
    const core::TypeDescriptor::Flags animated{.animate = true, .inspect = true};
    builder.name("NumberField").parts({"surface", "decrement", "increment", "text"}).event<Changed>();
    builder.property<&NumberField::value>("value", {.invalidation = measured, .flags = animated, .player = true});
    builder.property<&NumberField::minimum>("min", {.invalidation = measured, .flags = animated});
    builder.property<&NumberField::maximum>("max", {.invalidation = measured, .flags = animated});
    builder.property<&NumberField::step>("step", {.invalidation = measured, .minimum = 0.0, .flags = animated});
    builder.property<&NumberField::decimals>("decimals", {.invalidation = measured, .minimum = 0, .maximum = Typography::kMaxDecimals, .flags = {.inspect = true}});
    builder.choice<&NumberField::returnKey>("returnKey", {.invalidation = Invalidation::kNone, .flags = {.inspect = true}});
}

void NumberField::completeProperties(const PropertyReader& reader) {
    if (minimum > maximum) {
        reader.fail("min", "must not be greater than \"max\"");
    }

    // The text in the middle follows every change of the number, its range and its decimals, while the person who types a number keeps it as typed when the app sets that same number, such as the one that the last change reported.
    value = std::clamp(value, minimum, maximum);
    if (reader.has("value") || reader.has("min") || reader.has("max") || reader.has("decimals")) {
        std::string shown;
        Typography::appendNumber(shown, value, decimals);
        std::string typed;
        if (const std::optional<double> number = parseText(); number && field.isEditing()) {
            Typography::appendNumber(typed, *number, decimals);
        }

        if (typed != shown) {
            text = std::move(shown);
        }
    }
}

// The number that the text stands for, or nothing for a text that is no finite number. The keypads of many regions write decimals after a comma, which counts as the point.
std::optional<double> NumberField::parseText() const {
    std::string written = text;
    if (const std::size_t comma = written.find(','); decimals > 0 && comma != std::string::npos && written.find('.') == std::string::npos) {
        written[comma] = '.';
    }

    double parsed = 0.0;
    const auto [end, error] = fast_float::from_chars(written.data(), written.data() + written.size(), parsed);
    const bool number = error == std::errc{} && end == written.data() + written.size() && std::isfinite(parsed);
    return number ? std::optional(parsed) : std::nullopt;
}

// The buttons keep their room at both ends of the longest number of the range, and the text keeps the padding of a control inside its field.
float NumberField::measureLeastWidth(Context& context) {
    return getButtonRoom(context) + measureValue(context) + context.getMetric(Theme::Metric::ControlPaddingX);
}

float NumberField::getButtonRoom(const Context& context) {
    return (context.getMetric(Theme::Metric::ControlHeight) + kButtons.gap) * 2.0F;
}

// The editor keeps half the padding of a control at each side of its text.
float NumberField::measureValue(Context& context) {
    const float widest = NumberRange::measure(context, value, minimum, maximum, decimals);
    return widest + context.getMetric(Theme::Metric::ControlPaddingX) + Surfaces::getPadding(context, Theme::Surface::Field).getHorizontal();
}

// A field offered less room than its number needs, with buttons that gave up all the width they can, reports what it needs, as a label with a long word does, so a row that wraps gives it a line of its own.
math::Vec2 NumberField::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const float height = context.getMetric(Theme::Metric::ControlHeight);
    const float shown = measureValue(context);
    const float needed = std::min(getButtonRoom(context) + shown, std::ceil(shown / kButtons.valueShare));
    const float wanted = std::max(height * 2.0F + kValueWidth, measureLeastWidth(context));
    const math::Vec2 size{std::max(needed, std::min(constraints.getAvailableWidth(), wanted)), height};

    // The editor between the buttons is as tall as the field, which is all that places its line.
    reportBaseline(EditableText::getBaseline(context, size, {}));
    return size;
}

// The signs of the buttons are strokes of one weight, so the minus is as long and as thick as the bar of the plus, which the hyphen of a font is not.
void NumberField::paintSign(Painter& painter, Context& context, const math::Rect2D& button, bool plus) {
    const math::Vec2 center = button.getCenter();
    const float arm = std::round(std::min(button.width, button.height) * kSignArm);
    const float width = std::round(context.getMetric(Theme::Metric::StrokeWidth) * kSignWeight);
    const math::Color color = context.getColor(Theme::Color::Text);
    Widgets::line(painter, {center.x - arm, center.y - width * 0.5F}, {center.x + arm, center.y - width * 0.5F}, width, color);

    if (plus) {
        Widgets::line(painter, {center.x - width * 0.5F, center.y - arm}, {center.x - width * 0.5F, center.y + arm}, width, color);
    }
}

// The surfaces of the buttons follow the pointer and paint as the highlight under the signs, and the editor paints its field between them.
void NumberField::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const StepButtons parts = StepButtons::place(context, paintContext.getContent(), kButtons);
    paintSign(painter, context, parts.previous, false);
    paintSign(painter, context, parts.next, true);
    field.paint(painter, context);
    recordSelection(context);
    recordCaret(context);
}

void NumberField::paintHighlight(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const StepButtons parts = StepButtons::place(context, paintContext.getContent(), kButtons);
    Widgets::paintButtonSurface(painter, context, parts.previous, Widgets::ButtonVariant::Default, false, minusState);
    Widgets::paintButtonSurface(painter, context, parts.next, Widgets::ButtonVariant::Default, false, plusState);
}

void NumberField::recordSelection(Context& context) {
    Painter painter(beginLayer(PaintLayer::Selection));
    field.paintSelection(painter, context);
}

void NumberField::recordCaret(Context& context) {
    Painter painter(beginLayer(PaintLayer::Caret));
    field.paintCaret(painter, context);
}

void NumberField::render(Context& context, const math::Rect2D& bounds) {
    const StepButtons parts = StepButtons::place(context, bounds, kButtons);
    const float radius = context.getMetric(Theme::Metric::ControlRadius);

    context.pushId("minus");
    const Widgets::Interaction lowered = Widgets::interact(context, parts.previous, radius);
    minusState = lowered.state;
    context.popId();
    context.pushId("plus");
    const Widgets::Interaction raised = Widgets::interact(context, parts.next, radius);
    plusState = raised.state;
    context.popId();
    const bool lower = lowered.clicked;
    const bool raise = raised.clicked;

    // Numeric keypads have no minus sign, so a field that takes negative numbers types on the text keyboard.
    const platform::TextInput::Keyboard keypad = decimals > 0 ? platform::TextInput::Keyboard::Decimal : platform::TextInput::Keyboard::Number;
    const platform::TextInput::Keyboard keyboard = minimum < 0.0 ? platform::TextInput::Keyboard::Text : keypad;
    const EditableText::Options options{.input = {.keyboard = keyboard, .returnKey = returnKey, .capitalization = platform::TextInput::Capitalization::None}, .focus = takeFocusRequest(), .centered = true};
    const math::Vec2 offset = getBounds().getMin() - getLayoutBounds().getMin();
    const EditableText::Result typed = field.update(context, parts.value, offset, text, options);
    if (typed.fieldChanged) {
        invalidatePaint();
    }

    if (typed.selectionChanged) {
        recordSelection(context);
    }

    if (typed.caretChanged) {
        recordCaret(context);
    }

    // The element of the field reads and edits the text between the buttons, which take the focus before it.
    AccessibilityTree& accessibility = context.getAccessibility();
    if (platform::AccessibilityElement* element = accessibility.findDrawnElement()) {
        field.describeText(*element);
        accessibility.aim(typed.item);
    }

    if (typed.changed) {
        context.playSound(Theme::Sound::Type);
    }

    const bool editing = field.isEditing();
    const bool committed = typed.submitted || typed.ended;
    double next = value;
    if (lower || raise) {
        next = std::clamp(value + (raise ? step : -step), minimum, maximum);
        context.playSound(Theme::Sound::Step);
    } else if (typed.changed || committed) {
        // A typed number inside the range counts at once, and one outside it waits until the editing ends, which brings it into the range. The text that the number itself shows, rounded to the decimals, is no typed number, so a visit to the field leaves the number as it was.
        const std::optional<double> parsed = parseText();
        std::string shown;
        Typography::appendNumber(shown, value, decimals);
        const bool written = typed.changed || text != shown;
        if (parsed && written && (committed || (*parsed >= minimum && *parsed <= maximum))) {
            next = std::clamp(*parsed, minimum, maximum);
        }
    }

    if (!editing) {
        text.clear();
        Typography::appendNumber(text, next, decimals);
    }

    if (next != value) {
        value = next;
        if (!NumberRange::isMeasured(minimum, maximum)) {
            invalidateLayout();
        }

        context.emit(*this, Changed{.value = value});
    }
}

bool NumberField::handleKey(InputContext&, const KeyEvent& event) {
    return field.handleKey(event);
}

bool NumberField::handleText(InputContext&, const TextEvent& event) {
    return field.handleText(event);
}

bool NumberField::handleAction(InputContext&, const ActionEvent& event) {
    return field.handleAction(event);
}

// A reader moves through the digits, selects them and replaces them, as in a text field.
bool NumberField::describeAccessibility(Context&, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::TextField;
    element.actions = platform::AccessibilityElement::Activate | platform::AccessibilityElement::SetSelection | platform::AccessibilityElement::ReplaceText;
    return true;
}

} // namespace haylen::ui
