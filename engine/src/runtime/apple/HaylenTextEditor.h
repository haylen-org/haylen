#pragma once

#include <TargetConditionals.h>

#if !TARGET_OS_OSX
#import <UIKit/UIKit.h>

#include <cstdint>
#include <span>

#include "haylen/platform/TextInput.hpp"

@class HaylenUndoManager;

// Edits the focused field on iOS, tvOS and Mac Catalyst with a hidden text field, or a hidden text view for text areas, placed over the field in the view of the app. It keeps their text, selection and marked text in step with the engine and reports the frame of the software keyboard. Each kind of view comes twice, so a field that takes over from the field that edits gets the view that does not edit, and the first responder moves between the two as it moves between two native fields, which keeps the keyboard open with the traits of the new field. On tvOS the field presents the fullscreen keyboard, and the keyboard of a field that takes over comes once the one before it has left. On iOS and visionOS it shows the edit menu of the system for the field that edits.
@interface HaylenTextEditor : NSObject

- (void)edit:(const haylen::platform::TextInput::Field&)field;
- (void)finish;
- (void)act:(haylen::platform::TextInput::Action)action;

// The undo manager that the views answer the system with, which reads what the UI can undo and redo and sends it what the person asks for.
@property(nonatomic, readonly) HaylenUndoManager* history;

// Whether the field that edits shows a list of choices at its caret, whose keys its view leaves to the UI.
@property(nonatomic, readonly) BOOL choosing;

#if TARGET_OS_TV
// Whether the keyboard of the Apple TV stands over the app for the field that edits, or comes as soon as the one of another field has left. It ends as the keyboard starts to leave, so the app hears a press that follows at once.
@property(nonatomic, readonly) BOOL keyboardUp;

// Whether the keyboard of the Apple TV is on its way out, while UIKit still gives it every press.
@property(nonatomic, readonly) BOOL keyboardLeaving;

// Ends the edit as dismissed once its keyboard left or none came, whatever the reason was, so no field edits without a keyboard. The runtime calls it after every frame.
- (void)followKeyboard;
#else
// The left and right arrows with Shift, alone and by words with Option, while the selection is the one that the UI placed, whose direction UIKit takes from nobody. The editor then moves the end that the direction names, and a selection that the person makes any other way leaves the keys to UIKit.
@property(nonatomic, readonly) NSArray<UIKeyCommand*>* selectionCommands;
- (void)extendSelection:(UIKeyCommand*)command;

// The keys that move by rows while the UI moves the caret between the rows of the field that edits, or through the list that the field leads, whose view leaves them to the UI, and none otherwise.
@property(nonatomic, readonly) NSArray<UIKeyCommand*>* rowCommands;
- (void)moveByRows:(UIKeyCommand*)command;
#endif

// Applies the options of a field to a native field and returns whether any changed, which a view that already shows its keyboard must reload.
+ (BOOL)configure:(UIView<UITextInput>*)view options:(const haylen::platform::TextInput::Options&)options;
#if !TARGET_OS_TV && !TARGET_OS_MACCATALYST
// Shows the edit menu with the commands over the target, in framebuffer pixels, and returns `NO` while the field does not edit, since the menu takes its commands from the view that edits.
- (BOOL)showMenu:(std::uint64_t)menuField target:(const haylen::math::Rect2D&)target commands:(std::span<const haylen::platform::TextInput::EditCommand>)commands;
- (void)hideMenu;

// Whether the edit menu shows, and whether it offers the action, which the views that edit answer UIKit with while it shows, so the menu holds the commands of the field alone.
@property(nonatomic, readonly) BOOL showsMenu;
- (BOOL)offers:(SEL)action;
#endif

@end
#endif
