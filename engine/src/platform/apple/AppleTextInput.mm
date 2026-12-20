#import "platform/apple/AppleTextInput.hpp"

#include <algorithm>
#include <string>

#include "haylen/core/ContractError.hpp"
#include "haylen/platform/Event.hpp"
#include "platform/NativeWindow.hpp"
#include "platform/Player.hpp"

#if TARGET_OS_OSX
#import "platform/apple/HaylenFieldEditor.h"
#else
#import "platform/apple/HaylenTextEditor.h"
#endif
#import "platform/apple/HaylenFormFields.h"

namespace haylen::platform {

TextInput& AppleTextInput::getShared() {
    static AppleTextInput& input = *new AppleTextInput();
    return input;
}

#if TARGET_OS_OSX
AppleTextInput::AppleTextInput() : editor([HaylenFieldEditor new]), formFields([HaylenFormFields new]) {}
#else
AppleTextInput::AppleTextInput() : editor([HaylenTextEditor new]), formFields([HaylenFormFields new]) {}
#endif

void AppleTextInput::edit(const Field& field) {
    [editor edit:field];
    if (field.id != edited) {
        edited = field.id;
        [formFields show:visible editing:edited];
    }
}

void AppleTextInput::finish() {
    [editor finish];
    edited = kKeyboardField;
    [formFields show:visible editing:edited];
}

void AppleTextInput::setVisibleFields(std::span<const Field> fields, float) {
    visible.assign(fields.begin(), fields.end());
    [formFields show:visible editing:edited];
}

void AppleTextInput::submitForm(std::uint64_t form) {
    [formFields submit:form fields:visible];
}

#if TARGET_OS_OSX
void AppleTextInput::showEditMenu(std::uint64_t field, const math::Rect& target, std::span<const EditCommand> commands) {
    if (![editor showMenu:field target:target commands:commands]) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "AppKit shows the edit menu only for the field that edits, with the titles of the items of the main menu of the app, so the UI shows its own for this field or for a command that the main menu lacks.");
    }
}

void AppleTextInput::hideEditMenu() {
    [editor hideMenu];
}
#elif !TARGET_OS_TV && !TARGET_OS_MACCATALYST
void AppleTextInput::showEditMenu(std::uint64_t field, const math::Rect& target, std::span<const EditCommand> commands) {
    if (![editor showMenu:field target:target commands:commands]) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "UIKit shows the edit menu only for the field that edits, so the UI shows its own for this field.");
    }
}

void AppleTextInput::hideEditMenu() {
    [editor hideMenu];
}
#endif

int AppleTextInput::toCodePoints(NSString* text, NSUInteger offset) noexcept {
    int count = 0;
    const NSUInteger end = std::min(offset, text.length);
    for (NSUInteger index = 0; index < end; ++count) {
        index += CFStringIsSurrogateHighCharacter([text characterAtIndex:index]) ? 2 : 1;
    }

    return count;
}

NSUInteger AppleTextInput::toUtf16(NSString* text, int codePoints) noexcept {
    NSUInteger index = 0;
    for (int count = 0; count < codePoints && index < text.length; ++count) {
        index += CFStringIsSurrogateHighCharacter([text characterAtIndex:index]) ? 2 : 1;
    }

    return std::min(index, text.length);
}

void AppleTextInput::report(std::uint64_t field, std::uint64_t revision, NSString* text, NSRange selection, NSRange marked) {
    const bool composing = marked.location != NSNotFound && marked.length > 0;
    TextInput::Edit edit{.field = field, .revision = revision, .text = std::string(text.UTF8String), .selectionStart = toCodePoints(text, selection.location), .selectionEnd = toCodePoints(text, NSMaxRange(selection))};
    if (composing) {
        edit.compositionStart = toCodePoints(text, marked.location);
        edit.compositionEnd = toCodePoints(text, NSMaxRange(marked));
    }

    Player::postEvent({.type = Event::Type::TextEdited, .textEdit = std::move(edit)});
}

void AppleTextInput::act(std::uint64_t field, Action action) {
    Player::postEvent({.type = Event::Type::TextAction, .textEdit = {.field = field}, .textAction = action});
}

void AppleTextInput::command(std::uint64_t field, EditCommand command) {
    Player::postEvent({.type = Event::Type::TextCommand, .textEdit = {.field = field}, .textCommand = command});
}

void AppleTextInput::autofill(std::uint64_t field, std::string text) {
    Player::postEvent({.type = Event::Type::TextAutofilled, .textEdit = {.field = field, .text = std::move(text)}});
}

SEL AppleTextInput::getSelector(EditCommand command) noexcept {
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

CGRect AppleTextInput::toPoints(const math::Rect& rect) noexcept {
    const CGFloat scale = NativeWindow::getScale();
    return CGRectMake(rect.x / scale, rect.y / scale, rect.width / scale, rect.height / scale);
}

math::Rect AppleTextInput::toPixels(CGRect rect) noexcept {
    const auto scale = static_cast<CGFloat>(NativeWindow::getScale());
    return {static_cast<float>(rect.origin.x * scale), static_cast<float>(rect.origin.y * scale), static_cast<float>(rect.size.width * scale), static_cast<float>(rect.size.height * scale)};
}

} // namespace haylen::platform
