#import "runtime/apple/HaylenTextField.h"

#if !TARGET_OS_OSX
#import "runtime/apple/HaylenTextEditor.h"
#import "runtime/apple/HaylenUndoManager.h"

@implementation HaylenTextField

// The menus, the keys and the gestures of the system that undo and redo ask the undo manager of the view that edits.
- (NSUndoManager*)undoManager {
    return self.editor.history;
}

- (NSArray<UIKeyCommand*>*)keyCommands {
    UIKeyCommand* tab = [UIKeyCommand keyCommandWithInput:@"\t" modifierFlags:0 action:@selector(next:)];
    UIKeyCommand* backTab = [UIKeyCommand keyCommandWithInput:@"\t" modifierFlags:UIKeyModifierShift action:@selector(previous:)];
    UIKeyCommand* escape = [UIKeyCommand keyCommandWithInput:UIKeyInputEscape modifierFlags:0 action:@selector(cancel:)];
    tab.wantsPriorityOverSystemBehavior = YES;
    backTab.wantsPriorityOverSystemBehavior = YES;
    escape.wantsPriorityOverSystemBehavior = YES;
    NSArray<UIKeyCommand*>* commands = @[ tab, backTab, escape ];
#if TARGET_OS_TV
    return commands;
#else
    return [[commands arrayByAddingObjectsFromArray:self.editor.selectionCommands] arrayByAddingObjectsFromArray:self.editor.rowCommands];
#endif
}

#if !TARGET_OS_TV
- (void)extendSelection:(UIKeyCommand*)command {
    [self.editor extendSelection:command];
}

- (void)moveByRows:(UIKeyCommand*)command {
    [self.editor moveByRows:command];
}
#endif

- (void)next:(UIKeyCommand*)command {
    [self.editor act:haylen::platform::TextInput::Action::Next];
}

- (void)previous:(UIKeyCommand*)command {
    [self.editor act:haylen::platform::TextInput::Action::Previous];
}

- (void)cancel:(UIKeyCommand*)command {
    [self.editor act:haylen::platform::TextInput::Action::Cancel];
}

#if !TARGET_OS_TV && !TARGET_OS_MACCATALYST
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
