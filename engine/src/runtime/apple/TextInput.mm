#import "runtime/apple/TextInput.hpp"

#include <algorithm>
#include <string>

#include "haylen/core/ContractError.hpp"
#include "haylen/platform/Event.hpp"
#include "runtime/NativeWindow.hpp"
#include "runtime/Player.hpp"

#if TARGET_OS_OSX
#import "runtime/apple/HaylenFieldEditor.h"
#else
#import "runtime/apple/HaylenTextEditor.h"
#endif
#import "runtime/apple/HaylenFormFields.h"
#import "runtime/apple/Strings.hpp"

namespace haylen::platform::apple {

#if TARGET_OS_OSX
TextInput::TextInput() : editor([HaylenFieldEditor new]), formFields([HaylenFormFields new]) {}
#else
TextInput::TextInput() : editor([HaylenTextEditor new]), formFields([HaylenFormFields new]) {}
#endif

void TextInput::edit(const Field& field) {
    [editor edit:field];
    if (field.id != edited) {
        edited = field.id;
        [formFields show:visible editing:edited];
    }
}

void TextInput::finish() {
    [editor finish];
    edited = kKeyboardField;
    [formFields show:visible editing:edited];
}

void TextInput::setVisibleFields(std::span<const Field> fields, float) {
    visible.assign(fields.begin(), fields.end());
    [formFields show:visible editing:edited];
}

void TextInput::submitForm(std::uint64_t form) {
    [formFields submit:form fields:visible];
}

#if TARGET_OS_OSX
void TextInput::showEditMenu(std::uint64_t field, const math::Rect2D& target, std::span<const EditCommand> commands) {
    if (![editor showMenu:field target:target commands:commands]) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "AppKit shows the edit menu only for the field that edits, with the titles of the items of the main menu of the app, so the UI shows its own for this field or for a command that the main menu lacks.");
    }
}

void TextInput::hideEditMenu() {
    [editor hideMenu];
}
#elif !TARGET_OS_TV && !TARGET_OS_MACCATALYST
void TextInput::showEditMenu(std::uint64_t field, const math::Rect2D& target, std::span<const EditCommand> commands) {
    if (![editor showMenu:field target:target commands:commands]) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "UIKit shows the edit menu only for the field that edits, so the UI shows its own for this field.");
    }
}

void TextInput::hideEditMenu() {
    [editor hideMenu];
}
#endif

#if TARGET_OS_TV
bool TextInput::isKeyboardUp() const noexcept {
    return editor.keyboardUp == YES;
}

bool TextInput::isKeyboardLeaving() const noexcept {
    return editor.keyboardLeaving == YES;
}

void TextInput::followKeyboard() {
    [editor followKeyboard];
}
#endif

int TextInput::toCodePoints(NSString* text, NSUInteger offset) noexcept {
    int count = 0;
    const NSUInteger end = std::min(offset, text.length);
    for (NSUInteger index = 0; index < end; ++count) {
        index += CFStringIsSurrogateHighCharacter([text characterAtIndex:index]) ? 2 : 1;
    }

    return count;
}

NSUInteger TextInput::toUtf16(NSString* text, int codePoints) noexcept {
    NSUInteger index = 0;
    for (int count = 0; count < codePoints && index < text.length; ++count) {
        index += CFStringIsSurrogateHighCharacter([text characterAtIndex:index]) ? 2 : 1;
    }

    return std::min(index, text.length);
}

void TextInput::report(std::uint64_t field, std::uint64_t revision, NSString* text, NSRange selection, NSRange marked) {
    const bool composing = marked.location != NSNotFound && marked.length > 0;
    platform::TextInput::Edit edit{.field = field, .revision = revision, .text = Strings::toUtf8(text), .selectionStart = toCodePoints(text, selection.location), .selectionEnd = toCodePoints(text, NSMaxRange(selection))};
    if (composing) {
        edit.compositionStart = toCodePoints(text, marked.location);
        edit.compositionEnd = toCodePoints(text, NSMaxRange(marked));
    }

    Player::postEvent({.type = Event::Type::TextEdited, .textEdit = std::move(edit)});
}

void TextInput::act(std::uint64_t field, Action action) {
    Player::postEvent({.type = Event::Type::TextAction, .textEdit = {.field = field}, .textAction = action});
}

void TextInput::command(std::uint64_t field, EditCommand command) {
    Player::postEvent({.type = Event::Type::TextCommand, .textEdit = {.field = field}, .textCommand = command});
}

void TextInput::autofill(std::uint64_t field, std::string text) {
    Player::postEvent({.type = Event::Type::TextAutofilled, .textEdit = {.field = field, .text = std::move(text)}});
}

SEL TextInput::getSelector(EditCommand command) noexcept {
    switch (command) {
    case EditCommand::Cut:
        return @selector(cut:);
    case EditCommand::Copy:
        return @selector(copy:);
    case EditCommand::Paste:
        return @selector(paste:);
    case EditCommand::SelectAll:
        return @selector(selectAll:);
    }

    return @selector(selectAll:);
}

CGRect TextInput::toPoints(const math::Rect2D& rect) noexcept {
    const CGFloat scale = NativeWindow::getScale();
    return CGRectMake(rect.x / scale, rect.y / scale, rect.width / scale, rect.height / scale);
}

math::Rect2D TextInput::toPixels(CGRect rect) noexcept {
    const auto scale = static_cast<CGFloat>(NativeWindow::getScale());
    return {static_cast<float>(rect.origin.x * scale), static_cast<float>(rect.origin.y * scale), static_cast<float>(rect.size.width * scale), static_cast<float>(rect.size.height * scale)};
}

} // namespace haylen::platform::apple
