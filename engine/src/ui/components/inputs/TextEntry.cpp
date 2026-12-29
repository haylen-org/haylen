#include "ui/components/inputs/TextEntry.hpp"

#include <algorithm>
#include <format>
#include <memory>
#include <stdexcept>
#include <string>

#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/PaintLayer.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/editing/EditableText.hpp"

namespace haylen::ui {

math::Vec2 TextEntry::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const math::Vec2 size{std::min(constraints.getAvailableWidth(), 320.0F), context.getMetric(Theme::Metric::ControlHeight)};
    reportBaseline(EditableText::getBaseline(context, size, {.input = {.keyboard = getKeyboard()}}));
    return size;
}

void TextEntry::readAllowed(PropertyReader& reader, std::string_view name, Invalidation what) {
    std::string characters = allowed ? allowed->getText() : std::string();
    reader.read(name, what, characters);
    if (characters.empty()) {
        allowed.reset();
        return;
    }

    try {
        allowed = std::make_shared<const text::CharacterSet>(characters);
    } catch (const std::invalid_argument& error) {
        reader.fail(name, std::format("must be the characters that the field takes, such as \"0-9\", but {}", error.what()));
    }
}

core::Json TextEntry::writeAllowed(std::string_view) const {
    return allowed ? core::Json(allowed->getText()) : core::Json("");
}

platform::TextInput::Options TextEntry::getInputOptions(platform::TextInput::Keyboard keyboard) const noexcept {
    const bool prose = keyboard == platform::TextInput::Keyboard::Text || keyboard == platform::TextInput::Keyboard::Multiline;
    return {.keyboard = keyboard, .returnKey = returnKey, .capitalization = capitalization.value_or(prose ? platform::TextInput::Capitalization::Sentences : platform::TextInput::Capitalization::None), .autocorrect = autocorrect, .maxLength = maxLength, .contentType = contentType};
}

// The field takes the whole box of the node, and its text lies inside the padding of its style.
void TextEntry::drawEntry(Context& context, float reserveStart, float reserveEnd, EditableText::Scrolling* scrolling) {
    const std::string_view hint = context.getText(placeholder);
    const math::Vec2 offset = getBounds().getMin() - getLayoutBounds().getMin();
    const EditableText::Options options{.placeholder = hint, .input = getInputOptions(getKeyboard()), .focus = takeFocusRequest(), .reserveStart = reserveStart, .reserveEnd = reserveEnd, .padding = getStylePadding(), .allowed = allowed, .scrolling = scrolling};
    const EditableText::Result result = field.update(context, getBounds(), offset, value, options);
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

    // The element of the field takes the text once the field took the value of this frame, so its runs always cover the value that a screen reader reads.
    if (platform::AccessibilityElement* element = context.getAccessibility().findDrawnElement()) {
        field.describeText(*element);
    }

    if (result.changed) {
        context.playSound(Theme::Sound::Type);
        context.emit(*this, Changed{.value = value});
    }

    if (!result.refused.empty()) {
        context.emit(*this, Refused{.text = result.refused});
    }

    selection.follow(context, *this, field.isEditing() ? &field.getSelection() : nullptr);

    if (result.submitted) {
        context.emit(*this, Submitted{.value = value});
    }
}

// The layers of the selection and the caret record again with the paint, so they take the colors of a theme that changed.
void TextEntry::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    field.paint(painter, context);
    painter.drawLayer(PaintLayer::Highlight);
    recordSelection(context);
    recordCaret(context);
}

void TextEntry::recordSelection(Context& context) {
    Painter painter(beginLayer(PaintLayer::Selection));
    field.paintSelection(painter, context);
}

void TextEntry::recordCaret(Context& context) {
    Painter painter(beginLayer(PaintLayer::Caret));
    field.paintCaret(painter, context);
}

bool TextEntry::handleKey(InputContext&, const KeyEvent& event) {
    return field.handleKey(event);
}

bool TextEntry::handleText(InputContext&, const TextEvent& event) {
    return field.handleText(event);
}

bool TextEntry::handleAction(InputContext&, const ActionEvent& event) {
    return field.handleAction(event);
}

// A finger or a pen held still on the field selects the word under it, as on the touch screens of every system.
GestureInterest TextEntry::getGestureInterest(const PointerEvent& down) const {
    return {.tap = true, .longPress = down.isOnScreen()};
}

// A reader moves through the text, selects in it and replaces it as the person would.
bool TextEntry::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::TextField;
    element.label.assign(context.getText(placeholder));

    element.actions = platform::AccessibilityElement::Activate | platform::AccessibilityElement::SetSelection | platform::AccessibilityElement::ReplaceText;
    return true;
}

} // namespace haylen::ui
