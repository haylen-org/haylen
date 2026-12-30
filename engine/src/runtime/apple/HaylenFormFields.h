#pragma once

#include <TargetConditionals.h>

#import <Foundation/Foundation.h>

#include <cstdint>
#include <span>

#include "haylen/platform/TextInput.hpp"

// The native fields, which the person never sees, of the forms on the screen besides the field that edits, one native field for each field of a form with its content type and its text, so the password and autofill services of the system see the whole form. A value that the system fills into one of them reaches the app as a `TextAutofilled` event. A sent form leaves the view of the app with its values, which the system reads as a sent account and offers to keep, while a form that leaves without being sent leaves empty.
@interface HaylenFormFields : NSObject

// Follows the fields on the screen, leaving out the field that edits, whose native field is the one of the editor.
- (void)show:(std::span<const haylen::platform::TextInput::Field>)fields editing:(std::uint64_t)edited;
- (void)submit:(std::uint64_t)form fields:(std::span<const haylen::platform::TextInput::Field>)fields;

@end
