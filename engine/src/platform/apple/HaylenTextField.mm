#import "platform/apple/HaylenTextField.h"

#if !TARGET_OS_OSX
#import "platform/apple/HaylenTextEditor.h"

@implementation HaylenTextField

- (NSArray<UIKeyCommand*>*)keyCommands {
    UIKeyCommand* tab = [UIKeyCommand keyCommandWithInput:@"\t" modifierFlags:0 action:@selector(next:)];
    UIKeyCommand* escape = [UIKeyCommand keyCommandWithInput:UIKeyInputEscape modifierFlags:0 action:@selector(cancel:)];
    tab.wantsPriorityOverSystemBehavior = YES;
    escape.wantsPriorityOverSystemBehavior = YES;
    return @[ tab, escape ];
}

- (void)next:(UIKeyCommand*)command {
    [self.editor act:haylen::platform::TextInput::Action::Next];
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
