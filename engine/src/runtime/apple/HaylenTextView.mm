#import "runtime/apple/HaylenTextView.h"

#if !TARGET_OS_OSX && !TARGET_OS_TV
#import "runtime/apple/HaylenTextEditor.h"

@implementation HaylenTextView

// While the UI shows a list of choices at the caret, the arrows of a hardware keyboard move in it and the return and tab keys accept the chosen one.
- (NSArray<UIKeyCommand*>*)keyCommands {
    UIKeyCommand* escape = [UIKeyCommand keyCommandWithInput:UIKeyInputEscape modifierFlags:0 action:@selector(cancel:)];
    escape.wantsPriorityOverSystemBehavior = YES;
    if (!self.editor.choosing) {
        UIKeyCommand* tab = [UIKeyCommand keyCommandWithInput:@"\t" modifierFlags:0 action:@selector(next:)];
        tab.wantsPriorityOverSystemBehavior = YES;
        NSArray<UIKeyCommand*>* commands = [@[ tab, escape ] arrayByAddingObjectsFromArray:self.editor.selectionCommands];
        const BOOL composing = self.markedTextRange != nil;
        return self.editor.rowMoves && !composing ? [commands arrayByAddingObjectsFromArray:[self rowCommands]] : commands;
    }

    UIKeyCommand* up = [UIKeyCommand keyCommandWithInput:UIKeyInputUpArrow modifierFlags:0 action:@selector(previousChoice:)];
    UIKeyCommand* down = [UIKeyCommand keyCommandWithInput:UIKeyInputDownArrow modifierFlags:0 action:@selector(nextChoice:)];
    UIKeyCommand* tab = [UIKeyCommand keyCommandWithInput:@"\t" modifierFlags:0 action:@selector(choose:)];
    UIKeyCommand* enter = [UIKeyCommand keyCommandWithInput:@"\r" modifierFlags:0 action:@selector(choose:)];
    NSArray<UIKeyCommand*>* commands = @[ up, down, tab, enter, escape ];
    for (UIKeyCommand* command in commands) {
        command.wantsPriorityOverSystemBehavior = YES;
    }

    return commands;
}

// The keys that move by rows on Apple platforms: the arrows up and down, P and N with Control, and the arrows left and right with Command, each with Shift to extend the selection. The keys that scroll, such as Page Up and Home, and the moves by words and paragraphs stay with the view.
- (NSArray<UIKeyCommand*>*)rowCommands {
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
    using Action = haylen::platform::TextInput::Action;
    const BOOL extends = (command.modifierFlags & UIKeyModifierShift) != 0;
    if ([command.input isEqualToString:UIKeyInputUpArrow] || [command.input isEqualToString:@"p"]) {
        [self.editor act:extends ? Action::ExtendRowUp : Action::MoveRowUp];
    } else if ([command.input isEqualToString:UIKeyInputDownArrow] || [command.input isEqualToString:@"n"]) {
        [self.editor act:extends ? Action::ExtendRowDown : Action::MoveRowDown];
    } else if ([command.input isEqualToString:UIKeyInputLeftArrow]) {
        [self.editor act:extends ? Action::ExtendRowLeft : Action::MoveRowLeft];
    } else {
        [self.editor act:extends ? Action::ExtendRowRight : Action::MoveRowRight];
    }
}

- (void)extendSelection:(UIKeyCommand*)command {
    [self.editor extendSelection:command];
}

- (void)next:(UIKeyCommand*)command {
    [self.editor act:haylen::platform::TextInput::Action::Next];
}

- (void)previousChoice:(UIKeyCommand*)command {
    [self.editor act:haylen::platform::TextInput::Action::PreviousChoice];
}

- (void)nextChoice:(UIKeyCommand*)command {
    [self.editor act:haylen::platform::TextInput::Action::NextChoice];
}

- (void)choose:(UIKeyCommand*)command {
    [self.editor act:haylen::platform::TextInput::Action::Choose];
}

- (void)cancel:(UIKeyCommand*)command {
    [self.editor act:haylen::platform::TextInput::Action::Cancel];
}

#if !TARGET_OS_MACCATALYST
// While the edit menu of its editor shows, the view offers the commands of the field alone, which UIKit gathers into the menu.
- (BOOL)canPerformAction:(SEL)action withSender:(id)sender {
    if (self.editor.showsMenu) {
        return [self.editor offers:action];
    }

    return [super canPerformAction:action withSender:sender];
}
#endif

@end
#endif
