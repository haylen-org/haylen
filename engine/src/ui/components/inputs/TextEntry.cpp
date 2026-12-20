#include "ui/components/inputs/TextEntry.hpp"

#include <algorithm>
#include <string>

#include "haylen/core/Utf8.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/PaintLayer.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/editing/TextEditor.hpp"

namespace haylen::ui {

math::Vec2 TextEntry::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const math::Vec2 size{std::min(constraints.getAvailableWidth(), 320.0F), context.getMetric(Theme::Metric::ControlHeight)};
    reportBaseline(TextEditor::getBaseline(context, size, {.input = {.keyboard = getKeyboard()}}));
    return size;
}

platform::TextInput::Options TextEntry::getInputOptions(platform::TextInput::Keyboard keyboard) const noexcept {
    const bool prose = keyboard == platform::TextInput::Keyboard::Text || keyboard == platform::TextInput::Keyboard::Multiline;
    return {.keyboard = keyboard, .returnKey = returnKey, .capitalization = capitalization.value_or(prose ? platform::TextInput::Capitalization::Sentences : platform::TextInput::Capitalization::None), .autocorrect = autocorrect, .maxLength = maxLength, .contentType = contentType};
}

// The field takes the whole box of the node, and its text lies inside the padding of its style.
void TextEntry::drawEntry(Context& context, float reserveStart, float reserveEnd, TextEditor::Scrolling* scrolling) {
    const std::string_view hint = context.getText(placeholder);
    const math::Vec2 offset = getBounds().getMin() - getLayoutBounds().getMin();
    const TextEditor::Options options{.placeholder = hint, .input = getInputOptions(getKeyboard()), .focus = takeFocusRequest(), .reserveStart = reserveStart, .reserveEnd = reserveEnd, .padding = getStylePadding(), .scrolling = scrolling};
    const TextEditor::Result result = TextEditor::update(context, getBounds(), offset, value, options, look);
    if (result.fieldChanged) {
        invalidatePaint();
    }

    if (result.barChanged) {
        invalidateHighlight();
    }

    if (result.selectionChanged) {
        recordSelection(context);
    }

    if (result.caretChanged) {
        recordCaret(context);
    }

    if (result.changed) {
        context.playSound(Theme::Sound::Type);
        context.emit(*this, Changed{.value = value});
    }

    if (result.submitted) {
        context.emit(*this, Submitted{.value = value});
    }
}

// The layers of the selection and the caret record again with the paint, so they take the colors of a theme that changed.
void TextEntry::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    TextEditor::paint(painter, context, look);
    painter.drawLayer(PaintLayer::Highlight);
    recordSelection(context);
    recordCaret(context);
}

void TextEntry::recordSelection(Context& context) {
    Painter painter(beginLayer(PaintLayer::Selection));
    TextEditor::paintSelection(painter, context, look);
}

void TextEntry::recordCaret(Context& context) {
    Painter painter(beginLayer(PaintLayer::Caret));
    TextEditor::paintCaret(painter, context, look);
}

// A finger held still on the field selects the word under it, as on the touch screens of every system.
GestureInterest TextEntry::getGestureInterest(const PointerEvent& down) const {
    return {.tap = true, .longPress = down.device == PointerEvent::Device::Touch};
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
