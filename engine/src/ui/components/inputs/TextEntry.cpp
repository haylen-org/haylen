#include "ui/components/inputs/TextEntry.hpp"

#include <algorithm>
#include <string>

#include "haylen/core/Utf8.hpp"
#include "haylen/ui/Context.hpp"
#include "ui/TextEditor.hpp"

namespace haylen::ui {

void TextEntry::readProperties(PropertyReader& reader) {
    reader.read("value", Invalidation::kLayout | Invalidation::kAccessibility, value);
    reader.read("placeholder", Invalidation::kLayout | Invalidation::kAccessibility, placeholder);
    reader.read("maxLength", Invalidation::kLayout, maxLength, 0, 1 << 20);
    reader.readChoice<platform::TextInput::ReturnKey>("returnKey", Invalidation::kNone, returnKey, platform::TextInput::kReturnKeys);
    reader.read("autocorrect", Invalidation::kNone, autocorrect);
    if (reader.has("autocapitalize")) {
        platform::TextInput::Capitalization mode = platform::TextInput::Capitalization::None;
        reader.readChoice<platform::TextInput::Capitalization>("autocapitalize", Invalidation::kNone, mode, platform::TextInput::kCapitalizations);
        capitalization = mode;
    }

    readMore(reader);
}

math::Vec2 TextEntry::measureContent(Context& context, float availableWidth) {
    return {std::min(availableWidth, 320.0F), context.getMetric(Theme::Metric::ControlHeight)};
}

platform::TextInput::Options TextEntry::getInputOptions(platform::TextInput::Keyboard keyboard) const noexcept {
    const bool prose = keyboard == platform::TextInput::Keyboard::Text || keyboard == platform::TextInput::Keyboard::Multiline;
    return {.keyboard = keyboard, .returnKey = returnKey, .capitalization = capitalization.value_or(prose ? platform::TextInput::Capitalization::Sentences : platform::TextInput::Capitalization::None), .autocorrect = autocorrect, .maxLength = maxLength};
}

void TextEntry::drawEntry(Context& context, const math::Rect& bounds, platform::TextInput::Keyboard keyboard, float reserveStart, float reserveEnd, TextEditor::Scrolling* scrolling) {
    const std::string_view hint = context.getText(placeholder);
    const TextEditor::Result result = TextEditor::draw(context, bounds, value, {.placeholder = hint, .input = getInputOptions(keyboard), .focus = takeFocusRequest(), .reserveStart = reserveStart, .reserveEnd = reserveEnd, .scrolling = scrolling});
    if (result.changed) {
        context.playSound(Theme::Sound::Type);
        context.emit(*this, "change", {{"value", value}});
    }

    if (result.submitted) {
        context.emit(*this, "submit", {{"value", value}});
    }
}

// A secret field reads one bullet for every character it holds, never the characters.
bool TextEntry::describe(Context& context, platform::AccessibilityElement& element) const {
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
