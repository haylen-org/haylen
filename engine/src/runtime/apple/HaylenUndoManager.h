#pragma once

#import <Foundation/Foundation.h>

#include "haylen/platform/TextInput.hpp"

// The undo manager of the hidden view that edits a field. The UI keeps the one history of the field, so the manager records nothing: it answers the menus and the gestures of the system from what the UI can take back and bring back, and sends the UI the undo or the redo that the person asked for.
@interface HaylenUndoManager : NSUndoManager

// Follows the field that the view edits.
- (void)follow:(const haylen::platform::TextInput::Field&)value;

// Has nothing to undo or redo from here on, as the view stops editing.
- (void)finish;

@end
