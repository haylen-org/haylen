#import "runtime/apple/HaylenTextView.h"

#if !TARGET_OS_OSX && !TARGET_OS_TV
#import "runtime/apple/HaylenTextEditor.h"
#import "runtime/apple/HaylenUndoManager.h"

@implementation HaylenTextView

// The menus, the keys and the gestures of the system that undo and redo ask the undo manager of the view that edits.
- (NSUndoManager*)undoManager {
    return self.editor.history;
}

// While the UI shows a list of choices at the caret, the arrows of a hardware keyboard move in it and the return and tab keys accept the chosen one.
- (NSArray<UIKeyCommand*>*)keyCommands {
    UIKeyCommand* backTab = [UIKeyCommand keyCommandWithInput:@"\t" modifierFlags:UIKeyModifierShift action:@selector(previous:)];
    UIKeyCommand* escape = [UIKeyCommand keyCommandWithInput:UIKeyInputEscape modifierFlags:0 action:@selector(cancel:)];
    backTab.wantsPriorityOverSystemBehavior = YES;
    escape.wantsPriorityOverSystemBehavior = YES;
    if (!self.editor.choosing) {
        UIKeyCommand* tab = [UIKeyCommand keyCommandWithInput:@"\t" modifierFlags:0 action:@selector(next:)];
        tab.wantsPriorityOverSystemBehavior = YES;
        return [[@[ tab, backTab, escape ] arrayByAddingObjectsFromArray:self.editor.selectionCommands] arrayByAddingObjectsFromArray:self.editor.rowCommands];
    }

    UIKeyCommand* up = [UIKeyCommand keyCommandWithInput:UIKeyInputUpArrow modifierFlags:0 action:@selector(previousChoice:)];
    UIKeyCommand* down = [UIKeyCommand keyCommandWithInput:UIKeyInputDownArrow modifierFlags:0 action:@selector(nextChoice:)];
    UIKeyCommand* tab = [UIKeyCommand keyCommandWithInput:@"\t" modifierFlags:0 action:@selector(choose:)];
    UIKeyCommand* enter = [UIKeyCommand keyCommandWithInput:@"\r" modifierFlags:0 action:@selector(choose:)];
    NSArray<UIKeyCommand*>* commands = @[ up, down, tab, backTab, enter, escape ];
    for (UIKeyCommand* command in commands) {
        command.wantsPriorityOverSystemBehavior = YES;
    }

    return commands;
}

- (void)moveByRows:(UIKeyCommand*)command {
    [self.editor moveByRows:command];
}

- (void)extendSelection:(UIKeyCommand*)command {
    [self.editor extendSelection:command];
}

- (void)next:(UIKeyCommand*)command {
    [self.editor act:haylen::platform::TextInput::Action::Next];
}

- (void)previous:(UIKeyCommand*)command {
    [self.editor act:haylen::platform::TextInput::Action::Previous];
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
