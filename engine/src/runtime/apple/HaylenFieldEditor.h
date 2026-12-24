#pragma once

#include <TargetConditionals.h>

#if TARGET_OS_OSX
#import <AppKit/AppKit.h>

#include <cstdint>
#include <span>

#include "haylen/platform/TextInput.hpp"

// The invisible text view that edits the focused field on macOS while it is the first responder of the window, with marked text, dead keys, the emoji picker and dictation. Clicks pass through it to the view of the app, which places the caret itself. It also shows the edit menu of a field as a menu of the window.
@interface HaylenFieldEditor : NSTextView <NSTextViewDelegate>

- (void)edit:(const haylen::platform::TextInput::Field&)field;
- (void)finish;

// What Undo and Redo of the Edit menu call while the view edits, which the UI carries out on the history of the field.
- (void)undo:(id)sender;
- (void)redo:(id)sender;

// The kind of text that the password and autofill services of the system offer for a field.
+ (NSTextContentType)contentType:(haylen::platform::TextInput::ContentType)type;

// Shows the edit menu of the field with the commands under the target, in framebuffer pixels, and returns `NO` when the main menu of the app holds no item of a command, whose title the menu takes.
- (BOOL)showMenu:(std::uint64_t)menuField target:(const haylen::math::Rect2D&)target commands:(std::span<const haylen::platform::TextInput::EditCommand>)commands;
- (void)hideMenu;

@end
#endif
