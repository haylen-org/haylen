#import "runtime/apple/HaylenFieldEditor.h"

#if TARGET_OS_OSX
#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <utility>

#include "haylen/platform/BoundaryGuard.hpp"
#include "runtime/NativeWindow.hpp"
#import "runtime/apple/HaylenUndoManager.h"
#import "runtime/apple/Strings.hpp"
#import "runtime/apple/TextInput.hpp"

using haylen::platform::BoundaryGuard;
using haylen::platform::TextInput;

@implementation HaylenFieldEditor {
    std::uint64_t field;
    std::uint64_t revision;
    BOOL multiline;
    BOOL choosing;
    BOOL rowMoves;
    BOOL applying;
    HaylenUndoManager* history;
    NSMenu* menu;
    std::uint64_t menuField;
}

// The view is invisible, so it never corrects, completes, predicts or rewrites what the user types, since the system shows those changes in the view itself or in panels over it that the user would answer without seeing the text they change.
- (instancetype)init {
    self = [super initWithFrame:NSMakeRect(0.0, 0.0, 1.0, 1.0)];
    self.alphaValue = 0.0;
    self.richText = NO;
    self.importsGraphics = NO;
    self.allowsUndo = NO;
    history = [HaylenUndoManager new];
    self.automaticQuoteSubstitutionEnabled = NO;
    self.automaticDashSubstitutionEnabled = NO;
    self.automaticSpellingCorrectionEnabled = NO;
    self.continuousSpellCheckingEnabled = NO;
    self.grammarCheckingEnabled = NO;
    self.automaticTextReplacementEnabled = NO;
    self.automaticTextCompletionEnabled = NO;
    self.automaticLinkDetectionEnabled = NO;
    self.automaticDataDetectionEnabled = NO;
    self.smartInsertDeleteEnabled = NO;

    if (@available(macOS 14.0, *)) {
        self.inlinePredictionType = NSTextInputTraitTypeNo;
    }

    if (@available(macOS 15.0, *)) {
        self.mathExpressionCompletionType = NSTextInputTraitTypeNo;
        self.writingToolsBehavior = NSWritingToolsBehaviorNone;
    }

    self.delegate = self;
    return self;
}

- (NSView*)hitTest:(NSPoint)point {
    return nil;
}

// The engine picks the cursor of the pointer itself, the text cursor over the fields of the UI, so the invisible editor never sets one, neither through its cursor rects nor through the moves of the mouse, which reach it as the first responder and go on to the view of the app.
- (void)resetCursorRects {
}

- (void)cursorUpdate:(NSEvent*)event {
}

- (void)mouseMoved:(NSEvent*)event {
    [self.nextResponder mouseMoved:event];
}

- (void)edit:(const TextInput::Field&)value {
    NSWindow* window = (__bridge NSWindow*)haylen::platform::NativeWindow::getHandle();
    NSView* host = window.contentView;
    if (self.superview != host) {
        [host addSubview:self];
    }

    // The view of the app counts from the bottom left, while the engine counts from the top left.
    const CGRect bounds = haylen::platform::apple::TextInput::toPoints(value.bounds);
    self.frame = NSMakeRect(bounds.origin.x, host.bounds.size.height - bounds.origin.y - bounds.size.height, std::max<CGFloat>(bounds.size.width, 1.0), std::max<CGFloat>(bounds.size.height, 1.0));
    multiline = value.options.keyboard == TextInput::Keyboard::Multiline;
    choosing = value.options.choosing;
    rowMoves = value.options.rowMoves;

    // Passwords type with Roman input sources only, like secure text fields.
    const BOOL secure = value.options.keyboard == TextInput::Keyboard::Password;
    self.inputContext.allowedInputSourceLocales = secure ? @[ NSAllRomanInputSourcesLocaleIdentifier ] : nil;
    self.contentType = [HaylenFieldEditor contentType:value.options.contentType];

    [history follow:value];
    if (value.id != field || value.revision != revision) {
        field = value.id;
        revision = value.revision;
        applying = YES;
        NSString* text = haylen::platform::apple::Strings::toNSString(value.text);
        // The text of the UI ends a composition, such as an undo that takes it back, so the input method drops what it holds of it.
        if (self.hasMarkedText) {
            [self.inputContext discardMarkedText];
            [self unmarkText];
        }

        if (![self.string isEqualToString:text]) {
            self.string = text;
        }

        const NSUInteger start = haylen::platform::apple::TextInput::toUtf16(text, value.selectionStart);
        [self select:NSMakeRange(start, haylen::platform::apple::TextInput::toUtf16(text, value.selectionEnd) - start) backward:value.selectionBackward];
        applying = NO;
    }

    if (window.firstResponder != self) {
        [window makeFirstResponder:self];
    }
}

- (NSUndoManager*)undoManager {
    return history;
}

// The Edit menu reaches the first responder before the window, whose own undo manager has nothing to undo, so once no field edits, AppKit disables both items and the keys reach the app.
- (void)undo:(id)sender {
    [history undo];
}

- (void)redo:(id)sender {
    [history redo];
}

- (BOOL)validateMenuItem:(NSMenuItem*)item {
    if (item.action == @selector(undo:)) {
        return history.canUndo;
    }

    if (item.action == @selector(redo:)) {
        return history.canRedo;
    }

    return [super validateMenuItem:item];
}

// A selection that the program sets has no end that the next extension moves, so the last character of the selection joins it through the command that extends it, after which the keys go on from that end.
- (void)select:(NSRange)range backward:(BOOL)backward {
    if (range.length == 0) {
        self.selectedRange = range;
        return;
    }

    const NSUInteger last = backward ? range.location : NSMaxRange(range) - 1;
    const NSRange character = [self.string rangeOfComposedCharacterSequenceAtIndex:last];
    const NSRange rest = backward ? NSMakeRange(NSMaxRange(character), NSMaxRange(range) - std::min(NSMaxRange(range), NSMaxRange(character))) : NSMakeRange(range.location, std::max(range.location, character.location) - range.location);
    self.selectedRange = rest;
    if (backward) {
        [self moveBackwardAndModifySelection:nil];
    } else {
        [self moveForwardAndModifySelection:nil];
    }

    if (!NSEqualRanges(self.selectedRange, range)) {
        self.selectedRange = range;
    }
}

+ (NSTextContentType)contentType:(TextInput::ContentType)type {
    switch (type) {
    case TextInput::ContentType::Username:
        return NSTextContentTypeUsername;
    case TextInput::ContentType::Password:
        return NSTextContentTypePassword;
    case TextInput::ContentType::NewPassword:
        return NSTextContentTypeNewPassword;
    case TextInput::ContentType::OneTimeCode:
        return NSTextContentTypeOneTimeCode;
    case TextInput::ContentType::Email:
        return NSTextContentTypeEmailAddress;
    case TextInput::ContentType::Phone:
        return NSTextContentTypeTelephoneNumber;
    case TextInput::ContentType::Name:
        return NSTextContentTypeName;
    case TextInput::ContentType::GivenName:
        return NSTextContentTypeGivenName;
    case TextInput::ContentType::FamilyName:
        return NSTextContentTypeFamilyName;
    case TextInput::ContentType::StreetAddress:
        return NSTextContentTypeFullStreetAddress;
    case TextInput::ContentType::PostalCode:
        return NSTextContentTypePostalCode;
    case TextInput::ContentType::City:
        return NSTextContentTypeAddressCity;
    case TextInput::ContentType::Country:
        return NSTextContentTypeCountryName;
    case TextInput::ContentType::CreditCardNumber:
        return NSTextContentTypeCreditCardNumber;
    case TextInput::ContentType::CreditCardExpiration:
        return NSTextContentTypeCreditCardExpiration;
    case TextInput::ContentType::CreditCardSecurityCode:
        return NSTextContentTypeCreditCardSecurityCode;
    case TextInput::ContentType::Url:
        return NSTextContentTypeURL;
    case TextInput::ContentType::None:
        return nil;
    }

    return nil;
}

// The items take the titles of the commands from the main menu of the app, and the menu opens once the frame that asked for it ended, since AppKit tracks a menu in a loop of its own, in which the app goes on playing its frames. Paste stays the action of AppKit on this view, which pastes into the field that edits, since AppKit reads the pasteboard without asking the person only for a paste that the person started, so the menu shows only for that field.
- (BOOL)showMenu:(std::uint64_t)edited target:(const haylen::math::Rect2D&)target commands:(std::span<const TextInput::EditCommand>)commands {
    NSWindow* window = (__bridge NSWindow*)haylen::platform::NativeWindow::getHandle();
    if (edited != field || window.firstResponder != self) {
        return NO;
    }

    NSMenu* shown = [[NSMenu alloc] initWithTitle:@""];
    shown.autoenablesItems = NO;
    for (const TextInput::EditCommand command : commands) {
        const SEL action = haylen::platform::apple::TextInput::getSelector(command);
        NSMenuItem* main = [HaylenFieldEditor findItem:action in:NSApp.mainMenu];
        if (main == nil) {
            return NO;
        }

        const bool pastes = command == TextInput::EditCommand::Paste;
        NSMenuItem* item = [[NSMenuItem alloc] initWithTitle:main.title action:pastes ? action : @selector(pickCommand:) keyEquivalent:@""];
        item.target = self;
        item.tag = static_cast<NSInteger>(command);
        [shown addItem:item];
    }

    [menu cancelTracking];
    menu = shown;
    menuField = edited;

    // The view of the app counts from the bottom left, and the menu opens under the target.
    NSView* host = window.contentView;
    const CGRect bounds = haylen::platform::apple::TextInput::toPoints(target);
    const NSPoint location = NSMakePoint(bounds.origin.x, host.bounds.size.height - bounds.origin.y - bounds.size.height);
    // clang-format off
    dispatch_async(dispatch_get_main_queue(), ^{
        if (self->menu != shown) {
            return;
        }

        [shown popUpMenuPositioningItem:nil atLocation:location inView:host];
        if (self->menu == shown) {
            self->menu = nil;
        }
    });
    // clang-format on
    return YES;
}

- (void)hideMenu {
    [menu cancelTracking];
    menu = nil;
}

- (void)pickCommand:(NSMenuItem*)item {
    const auto command = static_cast<TextInput::EditCommand>(item.tag);
    BoundaryGuard::run(__func__, [&] { haylen::platform::apple::TextInput::command(menuField, command); });
}

+ (NSMenuItem*)findItem:(SEL)action in:(NSMenu*)parent {
    for (NSMenuItem* item in parent.itemArray) {
        if (item.action == action) {
            return item;
        }

        NSMenuItem* found = item.hasSubmenu ? [self findItem:action in:item.submenu] : nil;
        if (found != nil) {
            return found;
        }
    }

    return nil;
}

- (void)finish {
    NSWindow* window = (__bridge NSWindow*)haylen::platform::NativeWindow::getHandle();
    if (window.firstResponder == self) {
        [window makeFirstResponder:window.contentView];
    }

    [history finish];
    field = TextInput::kKeyboardField;
    revision = 0;
}

- (void)report {
    if (applying) {
        return;
    }

    BoundaryGuard::run(__func__, [&] { haylen::platform::apple::TextInput::report(field, revision, self.string, self.selectedRange, self.hasMarkedText ? self.markedRange : NSMakeRange(NSNotFound, 0)); });
}

- (void)textDidChange:(NSNotification*)notification {
    [self report];
}

- (void)textViewDidChangeSelection:(NSNotification*)notification {
    [self report];
}

// The commands of the system that move by the rows and the pages of a text, which the UI carries out on the rows that it shows. The moves by characters, words, paragraphs and the whole text stay with the view, and so do the keys that scroll it, such as Home and End.
+ (std::optional<TextInput::Action>)moveFor:(SEL)command {
    const std::array<std::pair<SEL, TextInput::Action>, 16> moves{{
        {@selector(moveUp:), TextInput::Action::MoveRowUp},
        {@selector(moveDown:), TextInput::Action::MoveRowDown},
        {@selector(moveToLeftEndOfLine:), TextInput::Action::MoveRowLeft},
        {@selector(moveToRightEndOfLine:), TextInput::Action::MoveRowRight},
        {@selector(moveToBeginningOfLine:), TextInput::Action::MoveRowStart},
        {@selector(moveToEndOfLine:), TextInput::Action::MoveRowEnd},
        {@selector(pageUp:), TextInput::Action::MovePageUp},
        {@selector(pageDown:), TextInput::Action::MovePageDown},
        {@selector(moveUpAndModifySelection:), TextInput::Action::ExtendRowUp},
        {@selector(moveDownAndModifySelection:), TextInput::Action::ExtendRowDown},
        {@selector(moveToLeftEndOfLineAndModifySelection:), TextInput::Action::ExtendRowLeft},
        {@selector(moveToRightEndOfLineAndModifySelection:), TextInput::Action::ExtendRowRight},
        {@selector(moveToBeginningOfLineAndModifySelection:), TextInput::Action::ExtendRowStart},
        {@selector(moveToEndOfLineAndModifySelection:), TextInput::Action::ExtendRowEnd},
        {@selector(pageUpAndModifySelection:), TextInput::Action::ExtendPageUp},
        {@selector(pageDownAndModifySelection:), TextInput::Action::ExtendPageDown},
    }};
    const auto found = std::ranges::find(moves, command, &std::pair<SEL, TextInput::Action>::first);
    return found != moves.end() ? std::optional(found->second) : std::nullopt;
}

// Return submits a single line and breaks a text area, tab moves on and with Shift back, escape cancels, and the text never takes a tab.
// While the UI shows a list of choices at the caret, the arrows move in it and the return and tab keys accept the chosen one, so the field leaves them to the UI.
- (BOOL)textView:(NSTextView*)textView doCommandBySelector:(SEL)command {
    if (choosing && (command == @selector(moveUp:) || command == @selector(moveDown:))) {
        const TextInput::Action action = command == @selector(moveUp:) ? TextInput::Action::PreviousChoice : TextInput::Action::NextChoice;
        BoundaryGuard::run(__func__, [&] { haylen::platform::apple::TextInput::act(field, action); });
        return YES;
    }

    if (choosing && (command == @selector(insertNewline:) || command == @selector(insertTab:))) {
        BoundaryGuard::run(__func__, [&] { haylen::platform::apple::TextInput::act(field, TextInput::Action::Choose); });
        return YES;
    }

    const std::optional<TextInput::Action> move = rowMoves && !self.hasMarkedText ? [HaylenFieldEditor moveFor:command] : std::nullopt;
    if (move) {
        BoundaryGuard::run(__func__, [&] { haylen::platform::apple::TextInput::act(field, *move); });
        return YES;
    }

    if (command == @selector(insertNewline:) && !multiline) {
        BoundaryGuard::run(__func__, [&] { haylen::platform::apple::TextInput::act(field, TextInput::Action::Submit); });
        return YES;
    }

    if (command == @selector(insertTab:)) {
        BoundaryGuard::run(__func__, [&] { haylen::platform::apple::TextInput::act(field, TextInput::Action::Next); });
        return YES;
    }

    if (command == @selector(insertBacktab:)) {
        BoundaryGuard::run(__func__, [&] { haylen::platform::apple::TextInput::act(field, TextInput::Action::Previous); });
        return YES;
    }

    if (command == @selector(cancelOperation:)) {
        BoundaryGuard::run(__func__, [&] { haylen::platform::apple::TextInput::act(field, TextInput::Action::Cancel); });
        return YES;
    }

    return NO;
}

@end
#endif
