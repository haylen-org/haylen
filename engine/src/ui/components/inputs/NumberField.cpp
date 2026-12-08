#include "ui/components/inputs/NumberField.hpp"

#include <algorithm>
#include <cmath>
#include <system_error>

#include <fast_float/fast_float.h>
#include <imgui.h>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "ui/TextEditor.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"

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
    builder.choice<platform::TextInput::kReturnKeys, &NumberField::returnKey>("returnKey", {.invalidation = Invalidation::kNone, .flags = {.inspect = true}});
}

void NumberField::completeProperties(const PropertyReader& reader) {
    if (minimum > maximum) {
        reader.fail("min", "must not be greater than \"max\"");
    }

    // The text in the middle follows every change of the number, its range and its decimals.
    value = std::clamp(value, minimum, maximum);
    if (reader.has("value") || reader.has("min") || reader.has("max") || reader.has("decimals")) {
        text.clear();
        Typography::appendNumber(text, value, decimals);
    }
}

math::Vec2 NumberField::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const float height = context.getMetric(Theme::Metric::ControlHeight);
    const math::Vec2 size{std::min(constraints.getAvailableWidth(), height * 2.0F + 160.0F), height};

    // The editor between the buttons is as tall as the field, which is all that places its line.
    reportBaseline(TextEditor::getBaseline(context, size, {}));
    return size;
}

// The signs of the buttons are strokes of one weight, so the minus is as long and as thick as the bar of the plus, which the hyphen of a font is not.
void NumberField::drawSign(Context& context, const math::Rect& button, bool plus) {
    const math::Vec2 center = button.getCenter();
    const float arm = std::round(button.height * kSignArm);
    const float width = std::round(context.getMetric(Theme::Metric::StrokeWidth) * kSignWeight);
    const math::Color color = context.getColor(Theme::Color::Text);
    Widgets::line(context, {center.x - arm, center.y - width * 0.5F}, {center.x + arm, center.y - width * 0.5F}, width, color);

    if (plus) {
        Widgets::line(context, {center.x - width * 0.5F, center.y - arm}, {center.x - width * 0.5F, center.y + arm}, width, color);
    }
}

void NumberField::render(Context& context, const math::Rect& bounds) {
    const float side = bounds.height;
    const math::Rect minus = context.mirror({bounds.x, bounds.y, side, side}, bounds);
    const math::Rect plus = context.mirror({bounds.getRight() - side, bounds.y, side, side}, bounds);
    const math::Rect middle = math::Rect::fromMinMax({bounds.x + side + 4.0F, bounds.y}, {bounds.getRight() - side - 4.0F, bounds.getBottom()});

    ImGui::PushID("minus");
    const bool lower = Widgets::button(context, minus, {}, nullptr, Widgets::ButtonVariant::Default, false, {}, {});
    drawSign(context, minus, false);
    ImGui::PopID();
    ImGui::PushID("plus");
    const bool raise = Widgets::button(context, plus, {}, nullptr, Widgets::ButtonVariant::Default, false, {}, {});
    drawSign(context, plus, true);
    ImGui::PopID();

    // Numeric keypads have no minus sign, so a field that takes negative numbers types on the text keyboard.
    const platform::TextInput::Keyboard keypad = decimals > 0 ? platform::TextInput::Keyboard::Decimal : platform::TextInput::Keyboard::Number;
    const platform::TextInput::Keyboard keyboard = minimum < 0.0 ? platform::TextInput::Keyboard::Text : keypad;
    const TextEditor::Result typed = TextEditor::draw(context, middle, text, {.input = {.keyboard = keyboard, .returnKey = returnKey, .capitalization = platform::TextInput::Capitalization::None}, .focus = takeFocusRequest(), .centered = true});
    if (typed.changed) {
        context.playSound(Theme::Sound::Type);
    }

    const bool editing = ImGui::IsItemActive();
    const bool committed = typed.submitted || ImGui::IsItemDeactivated();
    double next = value;
    if (lower || raise) {
        next = std::clamp(value + (raise ? step : -step), minimum, maximum);
        context.playSound(Theme::Sound::Step);
    } else if (typed.changed || committed) {
        // A typed number inside the range counts at once, and one outside it waits until the editing ends, which brings it into the range.
        double parsed = 0.0;
        const auto [end, error] = fast_float::from_chars(text.data(), text.data() + text.size(), parsed);
        const bool number = error == std::errc{} && end == text.data() + text.size() && std::isfinite(parsed);
        if (number && (committed || (parsed >= minimum && parsed <= maximum))) {
            next = std::clamp(parsed, minimum, maximum);
        }
    }

    if (!editing) {
        text.clear();
        Typography::appendNumber(text, next, decimals);
    }

    if (next != value) {
        value = next;
        context.emit(*this, Changed{.value = value});
    }
}

bool NumberField::describeAccessibility(Context&, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::TextField;
    element.value.assign(text);
    element.actions = platform::AccessibilityElement::Activate;
    return true;
}

} // namespace haylen::ui
