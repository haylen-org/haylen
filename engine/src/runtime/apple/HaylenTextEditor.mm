#import "runtime/apple/HaylenTextEditor.h"

#if !TARGET_OS_OSX
#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

#include "haylen/platform/BoundaryGuard.hpp"
#include "haylen/platform/Event.hpp"
#include "runtime/NativeWindow.hpp"
#include "runtime/Player.hpp"
#import "runtime/apple/HaylenTextField.h"
#import "runtime/apple/HaylenTextView.h"
#import "runtime/apple/HaylenUndoManager.h"
#import "runtime/apple/Strings.hpp"
#import "runtime/apple/TextInput.hpp"

using haylen::platform::BoundaryGuard;
using haylen::platform::TextInput;

#if TARGET_OS_TV
@interface HaylenTextEditor () <UITextFieldDelegate>
@end
#elif TARGET_OS_MACCATALYST
@interface HaylenTextEditor () <UITextFieldDelegate, UITextViewDelegate>
@end
#else
@interface HaylenTextEditor () <UITextFieldDelegate, UITextViewDelegate, UIEditMenuInteractionDelegate>
@end
#endif

@implementation HaylenTextEditor {
    std::array<HaylenTextField*, 2> textFields;
#if TARGET_OS_TV
    __weak UIViewController* presented;
    BOOL waiting;
    BOOL dismissed;
#else
    std::array<HaylenTextView*, 2> textViews;
    NSRange placedSelection;
    BOOL placedBackward;
    BOOL rowMoves;
    UIView* keyboardTracker;
    CADisplayLink* keyboardLink;
    CGRect keyboardEnd;
    // The animations of the tracker that began and did not end yet, since the system tells one move of the keyboard in several notifications.
    NSUInteger keyboardMoves;
#endif
    UIView<UITextInput>* current;
    std::uint64_t field;
    std::uint64_t revision;
    int maxLength;
    BOOL editing;
    BOOL applying;
    BOOL finishing;
#if !TARGET_OS_TV && !TARGET_OS_MACCATALYST
    UIEditMenuInteraction* menu;
    std::vector<TextInput::EditCommand> menuCommands;
    CGRect menuTarget;
#endif
}

- (instancetype)init {
    self = [super init];
    _history = [HaylenUndoManager new];
    for (HaylenTextField* __strong& view : textFields) {
        view = [self makeTextField];
    }
#if !TARGET_OS_TV
    for (HaylenTextView* __strong& view : textViews) {
        view = [self makeTextView];
    }

    keyboardTracker = [[UIView alloc] initWithFrame:CGRectZero];
    keyboardTracker.hidden = YES;
    keyboardTracker.userInteractionEnabled = NO;

    NSNotificationCenter* center = NSNotificationCenter.defaultCenter;
    [center addObserver:self selector:@selector(keyboardChanged:) name:UIKeyboardWillChangeFrameNotification object:nil];
    [center addObserver:self selector:@selector(keyboardChanged:) name:UIKeyboardWillHideNotification object:nil];
#endif
    return self;
}

// The editors stay hidden rather than transparent, since the system draws the caret, the selection, the bubbles of autocorrection and the inline predictions of a field in views of its own, which only a hidden field keeps from the screen, and the engine draws the field with its composition itself.
- (HaylenTextField*)makeTextField {
    HaylenTextField* view = [[HaylenTextField alloc] initWithFrame:CGRectMake(0.0, 0.0, 1.0, 1.0)];
    view.editor = self;
    view.delegate = self;
    view.hidden = YES;
    [view addTarget:self action:@selector(textChanged:) forControlEvents:UIControlEventEditingChanged];
    return view;
}

#if !TARGET_OS_TV
- (HaylenTextView*)makeTextView {
    HaylenTextView* view = [[HaylenTextView alloc] initWithFrame:CGRectMake(0.0, 0.0, 1.0, 1.0) textContainer:nil];
    view.editor = self;
    view.delegate = self;
    view.hidden = YES;
    return view;
}
#endif

// The view of the kind of the field: the one that edits it, or for a field that takes over from the one that edits, the view of its kind that does not edit.
- (UIView<UITextInput>*)viewFor:(const TextInput::Field&)value {
#if TARGET_OS_TV
    UIView<UITextInput>* first = textFields[0];
    UIView<UITextInput>* second = textFields[1];
#else
    const bool multiline = value.options.keyboard == TextInput::Keyboard::Multiline;
    UIView<UITextInput>* first = multiline ? textViews[0] : textFields[0];
    UIView<UITextInput>* second = multiline ? textViews[1] : textFields[1];
#endif
    if (current != first && current != second) {
        return first;
    }

    if (!editing || value.id == field) {
        return current;
    }

    return current == first ? second : first;
}

+ (UIKeyboardType)keyboardType:(TextInput::Keyboard)keyboard {
    switch (keyboard) {
    case TextInput::Keyboard::Number:
        return UIKeyboardTypeNumberPad;
    case TextInput::Keyboard::Decimal:
        return UIKeyboardTypeDecimalPad;
    case TextInput::Keyboard::Phone:
        return UIKeyboardTypePhonePad;
    case TextInput::Keyboard::Email:
        return UIKeyboardTypeEmailAddress;
    case TextInput::Keyboard::Url:
        return UIKeyboardTypeURL;
    case TextInput::Keyboard::Search:
        return UIKeyboardTypeWebSearch;
    default:
        return UIKeyboardTypeDefault;
    }
}

+ (UIReturnKeyType)returnKeyType:(TextInput::ReturnKey)key {
    switch (key) {
    case TextInput::ReturnKey::Done:
        return UIReturnKeyDone;
    case TextInput::ReturnKey::Go:
        return UIReturnKeyGo;
    case TextInput::ReturnKey::Next:
        return UIReturnKeyNext;
    case TextInput::ReturnKey::Search:
        return UIReturnKeySearch;
    case TextInput::ReturnKey::Send:
        return UIReturnKeySend;
    case TextInput::ReturnKey::Default:
        return UIReturnKeyDefault;
    }

    return UIReturnKeyDefault;
}

+ (UITextAutocapitalizationType)capitalizationType:(TextInput::Capitalization)capitalization {
    switch (capitalization) {
    case TextInput::Capitalization::Sentences:
        return UITextAutocapitalizationTypeSentences;
    case TextInput::Capitalization::Words:
        return UITextAutocapitalizationTypeWords;
    case TextInput::Capitalization::Characters:
        return UITextAutocapitalizationTypeAllCharacters;
    case TextInput::Capitalization::None:
        return UITextAutocapitalizationTypeNone;
    }

    return UITextAutocapitalizationTypeNone;
}

// The kind of text that the password and autofill services of the system offer for the field. Before iOS and tvOS 17 they offer nothing for the expiry and the security code of a card.
+ (UITextContentType)contentType:(TextInput::ContentType)type {
    switch (type) {
    case TextInput::ContentType::Username:
        return UITextContentTypeUsername;
    case TextInput::ContentType::Password:
        return UITextContentTypePassword;
    case TextInput::ContentType::NewPassword:
        return UITextContentTypeNewPassword;
    case TextInput::ContentType::OneTimeCode:
        return UITextContentTypeOneTimeCode;
    case TextInput::ContentType::Email:
        return UITextContentTypeEmailAddress;
    case TextInput::ContentType::Phone:
        return UITextContentTypeTelephoneNumber;
    case TextInput::ContentType::Name:
        return UITextContentTypeName;
    case TextInput::ContentType::GivenName:
        return UITextContentTypeGivenName;
    case TextInput::ContentType::FamilyName:
        return UITextContentTypeFamilyName;
    case TextInput::ContentType::StreetAddress:
        return UITextContentTypeFullStreetAddress;
    case TextInput::ContentType::PostalCode:
        return UITextContentTypePostalCode;
    case TextInput::ContentType::City:
        return UITextContentTypeAddressCity;
    case TextInput::ContentType::Country:
        return UITextContentTypeCountryName;
    case TextInput::ContentType::CreditCardNumber:
        return UITextContentTypeCreditCardNumber;
    case TextInput::ContentType::CreditCardExpiration:
        if (@available(iOS 17.0, tvOS 17.0, *)) {
            return UITextContentTypeCreditCardExpiration;
        }

        return nil;
    case TextInput::ContentType::CreditCardSecurityCode:
        if (@available(iOS 17.0, tvOS 17.0, *)) {
            return UITextContentTypeCreditCardSecurityCode;
        }

        return nil;
    case TextInput::ContentType::Url:
        return UITextContentTypeURL;
    case TextInput::ContentType::None:
        return nil;
    }

    return nil;
}

// Autocorrection offers its words in the bar of the keyboard, while inline predictions, math completion, smart insertion and the writing tools would change text inside the hidden view that the user never sees, so they stay off.
+ (BOOL)configure:(UIView<UITextInput>*)view options:(const TextInput::Options&)options {
    const UIKeyboardType keyboard = [self keyboardType:options.keyboard];
    const UIReturnKeyType returnKey = [self returnKeyType:options.returnKey];
    const BOOL secure = options.keyboard == TextInput::Keyboard::Password;
    const UITextAutocorrectionType correction = options.autocorrect ? UITextAutocorrectionTypeYes : UITextAutocorrectionTypeNo;
    const UITextAutocapitalizationType capitalization = [self capitalizationType:options.capitalization];
    UITextContentType content = [self contentType:options.contentType];
    const BOOL sameContent = view.textContentType == content || [view.textContentType isEqualToString:content];
    const BOOL changed = view.keyboardType != keyboard || view.returnKeyType != returnKey || view.isSecureTextEntry != secure || view.autocorrectionType != correction || view.autocapitalizationType != capitalization || !sameContent;
    view.keyboardType = keyboard;
    view.textContentType = content;
    view.returnKeyType = returnKey;
    view.secureTextEntry = secure;
    view.autocorrectionType = correction;
    view.spellCheckingType = options.autocorrect ? UITextSpellCheckingTypeYes : UITextSpellCheckingTypeNo;
    view.autocapitalizationType = capitalization;
    view.smartQuotesType = UITextSmartQuotesTypeNo;
    view.smartDashesType = UITextSmartDashesTypeNo;
    view.smartInsertDeleteType = UITextSmartInsertDeleteTypeNo;
    if (@available(iOS 17.0, tvOS 17.0, *)) {
        view.inlinePredictionType = UITextInlinePredictionTypeNo;
    }

    if (@available(iOS 18.0, tvOS 18.0, visionOS 2.0, *)) {
        view.mathExpressionCompletionType = UITextMathExpressionCompletionTypeNo;
    }
#if !TARGET_OS_TV
    if (@available(iOS 18.0, visionOS 2.4, *)) {
        view.writingToolsBehavior = UIWritingToolsBehaviorNone;
    }
#endif
    return changed;
}

+ (NSString*)textOf:(UIView<UITextInput>*)view {
    NSString* text = [view textInRange:[view textRangeFromPosition:view.beginningOfDocument toPosition:view.endOfDocument]];
    return text != nil ? text : @"";
}

+ (NSRange)rangeOf:(UITextRange*)range in:(UIView<UITextInput>*)view {
    const NSInteger start = [view offsetFromPosition:view.beginningOfDocument toPosition:range.start];
    const NSInteger end = [view offsetFromPosition:view.beginningOfDocument toPosition:range.end];
    return NSMakeRange(static_cast<NSUInteger>(start), static_cast<NSUInteger>(std::max(start, end) - start));
}

- (void)edit:(const TextInput::Field&)value {
    UIView* host = ((__bridge UIWindow*)haylen::platform::NativeWindow::getHandle()).rootViewController.view;
    UIView<UITextInput>* view = [self viewFor:value];
#if !TARGET_OS_TV
    const BOOL handingOver = view != current && current.isFirstResponder;
#endif
    current = view;

    if (view.superview != host) {
        [host addSubview:view];
    }

    const CGRect frame = haylen::platform::apple::TextInput::toPoints(value.bounds);
    view.frame = CGRectMake(frame.origin.x, frame.origin.y, std::max<CGFloat>(frame.size.width, 1.0), std::max<CGFloat>(frame.size.height, 1.0));
    maxLength = value.options.maxLength;
    _choosing = value.options.choosing;
#if !TARGET_OS_TV
    rowMoves = value.options.rowMoves;
#endif
    const BOOL reconfigured = [HaylenTextEditor configure:view options:value.options];

    [_history follow:value];
#if TARGET_OS_TV
    if (!editing || value.id != field) {
        dismissed = NO;
    }
#endif
    const BOOL replaces = !editing || value.id != field || value.revision != revision;
    const BOOL opens = !view.isFirstResponder;
    applying = YES;
    if (replaces) {
        field = value.id;
        revision = value.revision;
        [HaylenTextEditor write:haylen::platform::apple::Strings::toNSString(value.text) in:view];
    }

    editing = YES;

#if TARGET_OS_TV
    if (opens) {
        [self openKeyboard];
    } else if (reconfigured) {
        [view reloadInputViews];
    }
#else
    // A view that takes over from the other one becomes the first responder directly, which ends the editing of the other without a dismissal and without closing the keyboard, as the focus moves between native fields.
    if (opens) {
        finishing = handingOver;
        [view becomeFirstResponder];
        finishing = NO;
    } else if (reconfigured) {
        [view reloadInputViews];
    }
#endif

    // UIKit moves the caret of a field to the end of its text as the field becomes the first responder, so the selection of the UI goes in after that.
    if (replaces || opens) {
        [self placeSelection:value];
    }

    applying = NO;
}

+ (void)write:(NSString*)text in:(UIView<UITextInput>*)view {
#if TARGET_OS_TV
    static_cast<UITextField*>(view).text = text;
#else
    const BOOL same = view.markedTextRange == nil && [[HaylenTextEditor textOf:view] isEqualToString:text];
    if (!same && [view isKindOfClass:UITextView.class]) {
        static_cast<UITextView*>(view).text = text;
    } else if (!same) {
        static_cast<UITextField*>(view).text = text;
    }
#endif
}

- (void)placeSelection:(const TextInput::Field&)value {
    NSString* text = [HaylenTextEditor textOf:current];
    UITextPosition* start = [current positionFromPosition:current.beginningOfDocument offset:static_cast<NSInteger>(haylen::platform::apple::TextInput::toUtf16(text, value.selectionStart))];
    UITextPosition* end = [current positionFromPosition:current.beginningOfDocument offset:static_cast<NSInteger>(haylen::platform::apple::TextInput::toUtf16(text, value.selectionEnd))];
    if (start == nil || end == nil) {
        return;
    }

    current.selectedTextRange = [current textRangeFromPosition:start toPosition:end];
#if !TARGET_OS_TV
    placedSelection = [HaylenTextEditor rangeOf:current.selectedTextRange in:current];
    placedBackward = value.selectionBackward;
#endif
}

#if TARGET_OS_TV
// UIKit presents the keyboard of the Apple TV as a view controller over the app once a field becomes the first responder. While a keyboard is still on its way out it presents no other one, although the field becomes the first responder, so the field waits for the end of that transition.
- (void)openKeyboard {
    if (waiting || dismissed) {
        return;
    }

    finishing = YES;
    for (HaylenTextField* view : textFields) {
        if (view != current) {
            [view resignFirstResponder];
        }
    }
    finishing = NO;

    UIViewController* top = [HaylenTextEditor topController];
    id<UIViewControllerTransitionCoordinator> leaving = top.isBeingDismissed ? top.transitionCoordinator : nil;
    if (leaving != nil) {
        waiting = YES;
        // clang-format off
        [leaving animateAlongsideTransition:nil completion:^(id<UIViewControllerTransitionCoordinatorContext>) {
            BoundaryGuard::run("UIViewControllerTransitionCoordinator", [&] { [self keyboardLeft]; });
        }];
        // clang-format on
        return;
    }

    [current becomeFirstResponder];
    UIViewController* opened = [HaylenTextEditor topController];
    presented = opened != top ? opened : nil;
}

- (void)keyboardLeft {
    waiting = NO;
    if (editing && !current.isFirstResponder) {
        [self openKeyboard];
    }
}

+ (UIViewController*)topController {
    UIViewController* top = ((__bridge UIWindow*)haylen::platform::NativeWindow::getHandle()).rootViewController;
    while (top.presentedViewController != nil) {
        top = top.presentedViewController;
    }

    return top;
}

- (BOOL)keyboardUp {
    return editing && (waiting || (presented.presentingViewController != nil && !presented.isBeingDismissed));
}

- (BOOL)keyboardLeaving {
    return presented != nil && presented.isBeingDismissed;
}

- (void)followKeyboard {
    if (editing && !self.keyboardUp) {
        [self dismiss];
    }
}

// The engine hears once that the keyboard of the field left, and ends the edit in its next frame.
- (void)dismiss {
    if (!dismissed) {
        dismissed = YES;
        [self act:TextInput::Action::Dismissed];
    }
}
#endif

// The view of the app takes the keys of a hardware keyboard again once no field edits, since UIKit hands them to the first responder, and on the Apple TV the buttons of the controllers, which GameController keeps from UIKit only while that view is the first responder.
- (void)finish {
    [_history finish];
    editing = NO;
    finishing = YES;
    [current resignFirstResponder];
    finishing = NO;
    UIView* host = ((__bridge UIWindow*)haylen::platform::NativeWindow::getHandle()).rootViewController.view;
    [host becomeFirstResponder];
}

- (void)act:(TextInput::Action)action {
    if (editing) {
        BoundaryGuard::run(__func__, [&] { haylen::platform::apple::TextInput::act(field, action); });
    }
}

#if !TARGET_OS_TV && !TARGET_OS_MACCATALYST
// The menu belongs to the view that edits, since UIKit asks the view of a menu which commands it carries out, and hands the paste that the person picks to that view.
- (BOOL)showMenu:(std::uint64_t)menuField target:(const haylen::math::Rect2D&)target commands:(std::span<const TextInput::EditCommand>)commands {
    if (!editing || menuField != field || !current.isFirstResponder) {
        return NO;
    }

    if (menu == nil) {
        menu = [[UIEditMenuInteraction alloc] initWithDelegate:self];
    }

    if (menu.view != current) {
        [menu.view removeInteraction:menu];
        [current addInteraction:menu];
    }

    menuCommands.assign(commands.begin(), commands.end());
    menuTarget = [current convertRect:haylen::platform::apple::TextInput::toPoints(target) fromView:current.superview];
    UIEditMenuConfiguration* configuration = [UIEditMenuConfiguration configurationWithIdentifier:nil sourcePoint:CGPointMake(CGRectGetMidX(menuTarget), CGRectGetMinY(menuTarget))];
    [menu presentEditMenuWithConfiguration:configuration];
    return YES;
}

- (void)hideMenu {
    [menu dismissMenu];
}

- (BOOL)showsMenu {
    return !menuCommands.empty();
}

- (BOOL)offers:(SEL)action {
    return std::ranges::any_of(menuCommands, [action](TextInput::EditCommand command) { return haylen::platform::apple::TextInput::getSelector(command) == action; });
}

// The commands that UIKit suggests carry the titles and images of the system in the language of the person, and each one the person picks goes to the engine, which carries it out on the field. Paste stays the command of the system, which pastes into the hidden view that edits, since UIKit reads the pasteboard without asking the person only for a paste that the person picked in a control of the system.
- (UIMenu*)editMenuInteraction:(UIEditMenuInteraction*)interaction menuForConfiguration:(UIEditMenuConfiguration*)configuration suggestedActions:(NSArray<UIMenuElement*>*)suggestedActions {
    NSMutableArray<UIMenuElement*>* children = [NSMutableArray array];
    const std::uint64_t menuField = field;
    for (const TextInput::EditCommand command : menuCommands) {
        UICommand* suggested = [HaylenTextEditor findCommand:haylen::platform::apple::TextInput::getSelector(command) in:suggestedActions];
        if (suggested == nil) {
            continue;
        }

        if (command == TextInput::EditCommand::Paste) {
            [children addObject:suggested];
            continue;
        }

        // clang-format off
        [children addObject:[UIAction actionWithTitle:suggested.title image:suggested.image identifier:nil handler:^(UIAction*) {
            BoundaryGuard::run("UIEditMenuInteraction", [&] { haylen::platform::apple::TextInput::command(menuField, command); });
        }]];
        // clang-format on
    }

    return [UIMenu menuWithChildren:children];
}

- (CGRect)editMenuInteraction:(UIEditMenuInteraction*)interaction targetRectForConfiguration:(UIEditMenuConfiguration*)configuration {
    return menuTarget;
}

- (void)editMenuInteraction:(UIEditMenuInteraction*)interaction willDismissMenuForConfiguration:(UIEditMenuConfiguration*)configuration animator:(id<UIEditMenuInteractionAnimating>)animator {
    menuCommands.clear();
}

+ (UICommand*)findCommand:(SEL)action in:(NSArray<UIMenuElement*>*)elements {
    for (UIMenuElement* element in elements) {
        if ([element isKindOfClass:UICommand.class] && static_cast<UICommand*>(element).action == action) {
            return static_cast<UICommand*>(element);
        }

        if ([element isKindOfClass:UIMenu.class]) {
            UICommand* found = [self findCommand:action in:static_cast<UIMenu*>(element).children];
            if (found != nil) {
                return found;
            }
        }
    }

    return nil;
}
#endif

- (void)report {
    if (!editing || applying || current == nil) {
        return;
    }

    NSString* text = [HaylenTextEditor textOf:current];
    UITextRange* selected = current.selectedTextRange;
    const NSRange selection = selected != nil ? [HaylenTextEditor rangeOf:selected in:current] : NSMakeRange(text.length, 0);
#if !TARGET_OS_TV
    if (!NSEqualRanges(selection, placedSelection)) {
        placedSelection = NSMakeRange(0, 0);
    }
#endif

    UITextRange* marked = current.markedTextRange;
    BoundaryGuard::run(__func__, [&] { haylen::platform::apple::TextInput::report(field, revision, text, selection, marked != nil ? [HaylenTextEditor rangeOf:marked in:current] : NSMakeRange(NSNotFound, 0)); });
}

#if !TARGET_OS_TV
- (NSArray<UIKeyCommand*>*)selectionCommands {
    if (placedSelection.length == 0 || current.markedTextRange != nil) {
        return @[];
    }

    NSMutableArray<UIKeyCommand*>* commands = [NSMutableArray array];
    for (NSString* input in @[ UIKeyInputLeftArrow, UIKeyInputRightArrow ]) {
        [commands addObject:[UIKeyCommand keyCommandWithInput:input modifierFlags:UIKeyModifierShift action:@selector(extendSelection:)]];
        [commands addObject:[UIKeyCommand keyCommandWithInput:input modifierFlags:UIKeyModifierShift | UIKeyModifierAlternate action:@selector(extendSelection:)]];
    }

    for (UIKeyCommand* command in commands) {
        command.wantsPriorityOverSystemBehavior = YES;
    }

    return commands;
}

// The keys that move by rows on Apple platforms: the arrows up and down, P and N with Control, and the arrows left and right with Command, each with Shift to extend the selection. The keys that scroll, such as Page Up and Home, and the moves by words and paragraphs stay with the view.
- (NSArray<UIKeyCommand*>*)rowCommands {
    if (!rowMoves || current.markedTextRange != nil) {
        return @[];
    }

    NSMutableArray<UIKeyCommand*>* commands = [NSMutableArray array];
    NSDictionary<NSString*, NSNumber*>* keys = @{UIKeyInputUpArrow : @0, UIKeyInputDownArrow : @0, @"p" : @(UIKeyModifierControl), @"n" : @(UIKeyModifierControl), UIKeyInputLeftArrow : @(UIKeyModifierCommand), UIKeyInputRightArrow : @(UIKeyModifierCommand)};
    for (NSString* input in keys) {
        const UIKeyModifierFlags flags = keys[input].integerValue;
        [commands addObject:[UIKeyCommand keyCommandWithInput:input modifierFlags:flags action:@selector(moveByRows:)]];
        [commands addObject:[UIKeyCommand keyCommandWithInput:input modifierFlags:flags | UIKeyModifierShift action:@selector(moveByRows:)]];
    }

    for (UIKeyCommand* command in commands) {
        command.wantsPriorityOverSystemBehavior = YES;
    }

    return commands;
}

- (void)moveByRows:(UIKeyCommand*)command {
    using Action = TextInput::Action;
    const BOOL extends = (command.modifierFlags & UIKeyModifierShift) != 0;
    if ([command.input isEqualToString:UIKeyInputUpArrow] || [command.input isEqualToString:@"p"]) {
        [self act:extends ? Action::ExtendRowUp : Action::MoveRowUp];
    } else if ([command.input isEqualToString:UIKeyInputDownArrow] || [command.input isEqualToString:@"n"]) {
        [self act:extends ? Action::ExtendRowDown : Action::MoveRowDown];
    } else if ([command.input isEqualToString:UIKeyInputLeftArrow]) {
        [self act:extends ? Action::ExtendRowLeft : Action::MoveRowLeft];
    } else {
        [self act:extends ? Action::ExtendRowRight : Action::MoveRowRight];
    }
}

// The view tells which character lies beside the end that moves, which also tells the way through the text that the arrow goes in a text written from right to left.
- (void)extendSelection:(UIKeyCommand*)command {
    UITextRange* selected = current.selectedTextRange;
    if (selected == nil) {
        return;
    }

    UITextPosition* kept = placedBackward ? selected.end : selected.start;
    UITextPosition* moving = placedBackward ? selected.start : selected.end;
    const UITextLayoutDirection direction = [command.input isEqualToString:UIKeyInputLeftArrow] ? UITextLayoutDirectionLeft : UITextLayoutDirectionRight;
    UITextPosition* moved = [current positionFromPosition:moving inDirection:direction offset:1];
    if (moved == nil) {
        return;
    }

    if ((command.modifierFlags & UIKeyModifierAlternate) != 0) {
        moved = [self wordFrom:moving forward:[current comparePosition:moving toPosition:moved] == NSOrderedAscending];
    }

    const BOOL backward = [current comparePosition:moved toPosition:kept] == NSOrderedAscending;
    UITextRange* next = backward ? [current textRangeFromPosition:moved toPosition:kept] : [current textRangeFromPosition:kept toPosition:moved];
    placedSelection = [HaylenTextEditor rangeOf:next in:current];
    placedBackward = backward;
    current.selectedTextRange = next;
}

// The end of the word that comes next on the way forward, or the start of the one before on the way back. A password shows no words, so its text counts as one.
- (UITextPosition*)wordFrom:(UITextPosition*)position forward:(BOOL)forward {
    UITextPosition* edge = forward ? current.endOfDocument : current.beginningOfDocument;
    if (current.isSecureTextEntry) {
        return edge;
    }

    const UITextStorageDirection way = forward ? UITextStorageDirectionForward : UITextStorageDirectionBackward;
    const UITextStorageDirection back = forward ? UITextStorageDirectionBackward : UITextStorageDirectionForward;
    id<UITextInputTokenizer> words = current.tokenizer;
    UITextPosition* found = [words positionFromPosition:position toBoundary:UITextGranularityWord inDirection:way];
    while (found != nil && ![words isPosition:found withinTextUnit:UITextGranularityWord inDirection:back]) {
        UITextPosition* next = [words positionFromPosition:found toBoundary:UITextGranularityWord inDirection:way];
        found = next == nil || [current comparePosition:next toPosition:found] == NSOrderedSame ? nil : next;
    }

    return found != nil ? found : edge;
}
#endif

// The limit holds while the user types, and marked text of an input method waits until it is committed.
- (BOOL)allowsReplacing:(NSRange)range with:(NSString*)replacement in:(NSString*)text {
    if (maxLength <= 0 || replacement.length == 0 || current.markedTextRange != nil) {
        return YES;
    }

    NSString* next = [text stringByReplacingCharactersInRange:range withString:replacement];
    return haylen::platform::apple::TextInput::toCodePoints(next, next.length) <= maxLength;
}

- (void)textChanged:(UITextField*)sender {
    [self report];
}

- (void)textFieldDidChangeSelection:(UITextField*)sender {
    [self report];
}

- (BOOL)textField:(UITextField*)sender shouldChangeCharactersInRange:(NSRange)range replacementString:(NSString*)replacement {
    return [self allowsReplacing:range with:replacement in:sender.text != nil ? sender.text : @""];
}

- (BOOL)textFieldShouldReturn:(UITextField*)sender {
    [self act:TextInput::Action::Submit];
    return NO;
}

- (void)textFieldDidEndEditing:(UITextField*)sender {
    if (finishing) {
        return;
    }

#if TARGET_OS_TV
    [self dismiss];
#else
    [self act:TextInput::Action::Dismissed];
#endif
}

#if !TARGET_OS_TV
- (void)textViewDidChange:(UITextView*)sender {
    [self report];
}

- (void)textViewDidChangeSelection:(UITextView*)sender {
    [self report];
}

- (BOOL)textView:(UITextView*)sender shouldChangeTextInRange:(NSRange)range replacementText:(NSString*)replacement {
    return [self allowsReplacing:range with:replacement in:sender.text != nil ? sender.text : @""];
}

- (void)textViewDidEndEditing:(UITextView*)sender {
    if (!finishing) {
        [self act:TextInput::Action::Dismissed];
    }
}

// The notification tells where the keyboard stops with the duration and the curve of its animation. A hidden view of the root view animates to that frame with the same duration and curve, and a display link reports the frame of its presentation layer at every refresh until the animation ends, so the UI moves with each step of the keyboard. A keyboard that hides sends two notifications, and the animation of the second one, which finds the view on its way already, ends at once, so the view stays in the window until the last animation ended, whether it finished or something cut it short.
- (void)keyboardChanged:(NSNotification*)notification {
    UIView* host = [self keyboardHost];
    keyboardEnd = [self coveredFrame:notification in:host];
    const NSTimeInterval duration = [notification.userInfo[UIKeyboardAnimationDurationUserInfoKey] doubleValue];
    if (host == nil || duration <= 0.0) {
        if (keyboardMoves == 0) {
            [self finishKeyboard];
        }

        return;
    }

    if (keyboardLink == nil) {
        [host addSubview:keyboardTracker];
        keyboardTracker.frame = [self keyboardFrame:notification key:UIKeyboardFrameBeginUserInfoKey in:host];
        keyboardLink = [CADisplayLink displayLinkWithTarget:self selector:@selector(keyboardStepped:)];
        [keyboardLink addToRunLoop:NSRunLoop.mainRunLoop forMode:NSRunLoopCommonModes];
    }

    // The keyboard moves on a curve that no constant of UIKit names, and the options of an animation take it shifted by 16 bits as they take the curves that UIKit names.
    const NSUInteger curve = [notification.userInfo[UIKeyboardAnimationCurveUserInfoKey] unsignedIntegerValue];
    const UIViewAnimationOptions options = UIViewAnimationOptionBeginFromCurrentState | (curve << 16);
    const CGRect end = [self keyboardFrame:notification key:UIKeyboardFrameEndUserInfoKey in:host];
    UIView* tracker = keyboardTracker;
    ++keyboardMoves;
    // clang-format off
    [UIView animateWithDuration:duration delay:0.0 options:options animations:^{
        tracker.frame = end;
    } completion:^(BOOL) {
        if (--keyboardMoves == 0) {
            [self finishKeyboard];
        }
    }];
    // clang-format on
}

- (void)keyboardStepped:(CADisplayLink*)link {
    UIView* host = keyboardTracker.superview;
    CALayer* presentation = keyboardTracker.layer.presentationLayer;
    if (host != nil && presentation != nil) {
        [self postKeyboard:CGRectIntersection(presentation.frame, host.bounds)];
    }
}

- (void)finishKeyboard {
    [keyboardLink invalidate];
    keyboardLink = nil;
    [keyboardTracker removeFromSuperview];
    [self postKeyboard:keyboardEnd];
}

// The keyboard frame reaches the engine in framebuffer pixels of the view of the app, and a hidden keyboard covers nothing.
- (void)postKeyboard:(CGRect)frame {
    const haylen::math::Rect2D area = CGRectIsNull(frame) || CGRectIsEmpty(frame) ? haylen::math::Rect2D{} : haylen::platform::apple::TextInput::toPixels(frame);
    BoundaryGuard::run(__func__, [&] { haylen::platform::Player::postEvent({.type = haylen::platform::Event::Type::KeyboardChanged, .keyboardFrame = area}); });
}

// The root view of the app, which the keyboard covers. The keyboard of visionOS floats apart from the window of the app and covers nothing of it.
- (UIView*)keyboardHost {
#if TARGET_OS_VISION
    return nil;
#else
    UIView* host = ((__bridge UIWindow*)haylen::platform::NativeWindow::getHandle()).rootViewController.view;
    return host.window != nil ? host : nil;
#endif
}

// A frame of the keyboard that the notification holds under the key, in points of the view of the app, which is empty on visionOS, whose windows have no screen that a frame could be on.
- (CGRect)keyboardFrame:(NSNotification*)notification key:(NSString*)key in:(UIView*)host {
#if TARGET_OS_VISION
    return CGRectZero;
#else
    const CGRect screen = [notification.userInfo[key] CGRectValue];
    return [host convertRect:screen fromCoordinateSpace:host.window.windowScene.screen.coordinateSpace];
#endif
}

// The part of the view of the app that the keyboard covers once it stops, in points.
- (CGRect)coveredFrame:(NSNotification*)notification in:(UIView*)host {
    if (host == nil || [notification.name isEqualToString:UIKeyboardWillHideNotification]) {
        return CGRectZero;
    }

    return CGRectIntersection([self keyboardFrame:notification key:UIKeyboardFrameEndUserInfoKey in:host], host.bounds);
}
#endif

@end
#endif
