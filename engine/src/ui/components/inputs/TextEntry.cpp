#include "ui/components/inputs/TextEntry.hpp"

#include <algorithm>
#include <string>

#include "haylen/core/Utf8.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "ui/TextEditor.hpp"

namespace haylen::ui {

math::Vec2 TextEntry::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const math::Vec2 size{std::min(constraints.getAvailableWidth(), 320.0F), context.getMetric(Theme::Metric::ControlHeight)};
    reportBaseline(TextEditor::getBaseline(context, size, {.input = {.keyboard = getKeyboard()}}));
    return size;
}

platform::TextInput::Options TextEntry::getInputOptions(platform::TextInput::Keyboard keyboard) const noexcept {
    const bool prose = keyboard == platform::TextInput::Keyboard::Text || keyboard == platform::TextInput::Keyboard::Multiline;
    return {.keyboard = keyboard, .returnKey = returnKey, .capitalization = capitalization.value_or(prose ? platform::TextInput::Capitalization::Sentences : platform::TextInput::Capitalization::None), .autocorrect = autocorrect, .maxLength = maxLength};
}

void TextEntry::drawEntry(Context& context, const math::Rect& bounds, float reserveStart, float reserveEnd, TextEditor::Scrolling* scrolling) {
    const std::string_view hint = context.getText(placeholder);
    const TextEditor::Result result = TextEditor::draw(context, bounds, value, {.placeholder = hint, .input = getInputOptions(getKeyboard()), .focus = takeFocusRequest(), .reserveStart = reserveStart, .reserveEnd = reserveEnd, .scrolling = scrolling});
    if (result.changed) {
        context.playSound(Theme::Sound::Type);
        context.emit(*this, Changed{.value = value});
    }

    if (result.submitted) {
        context.emit(*this, Submitted{.value = value});
    }
}

// A secret field reads one bullet for every character it holds, never the characters.
bool TextEntry::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::TextField;
    element.label.assign(context.getText(placeholder));

    if (getKind() == "secretField") {
        for (std::size_t count = core::Utf8::countCodePoints(value); count > 0; --count) {
            element.value.append("\u2022");
        }
    } else {
        element.value.assign(value);
    }

    element.actions = platform::AccessibilityElement::Activate;
    return true;
}

} // namespace haylen::ui
