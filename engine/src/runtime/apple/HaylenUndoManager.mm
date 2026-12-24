#import "runtime/apple/HaylenUndoManager.h"

#include <cstdint>

#include "haylen/platform/BoundaryGuard.hpp"
#import "runtime/apple/TextInput.hpp"

using haylen::platform::BoundaryGuard;
using haylen::platform::TextInput;

@implementation HaylenUndoManager {
    std::uint64_t field;
    BOOL undoable;
    BOOL redoable;
}

- (instancetype)init {
    self = [super init];
    [self disableUndoRegistration];
    return self;
}

- (void)follow:(const TextInput::Field&)value {
    field = value.id;
    [self offerUndo:value.options.canUndo redo:value.options.canRedo];
}

- (void)finish {
    [self offerUndo:NO redo:NO];
}

// The bar of the keyboard of an iPad reads what it offers again at the notifications of the manager.
- (void)offerUndo:(BOOL)undo redo:(BOOL)redo {
    if (undo == undoable && redo == redoable) {
        return;
    }

    undoable = undo;
    redoable = redo;
    [NSNotificationCenter.defaultCenter postNotificationName:NSUndoManagerCheckpointNotification object:self];
}

- (BOOL)canUndo {
    return undoable;
}

- (BOOL)canRedo {
    return redoable;
}

- (void)undo {
    [self act:TextInput::Action::Undo when:undoable];
}

- (void)undoNestedGroup {
    [self undo];
}

- (void)redo {
    [self act:TextInput::Action::Redo when:redoable];
}

- (void)act:(TextInput::Action)action when:(BOOL)offered {
    if (offered) {
        BoundaryGuard::run(__func__, [&] { haylen::platform::apple::TextInput::act(field, action); });
    }
}

@end
