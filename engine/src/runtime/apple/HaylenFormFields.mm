#import "runtime/apple/HaylenFormFields.h"

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "haylen/platform/BoundaryGuard.hpp"
#include "runtime/NativeWindow.hpp"
#import "runtime/apple/Strings.hpp"
#import "runtime/apple/TextInput.hpp"

#if TARGET_OS_OSX
#import <AppKit/AppKit.h>

#import "runtime/apple/HaylenFieldEditor.h"
#else
#import <UIKit/UIKit.h>

#import "runtime/apple/HaylenTextEditor.h"
#endif

using haylen::platform::BoundaryGuard;
using haylen::platform::TextInput;

#if TARGET_OS_OSX
@interface HaylenFormFields () <NSTextFieldDelegate>
@end
#endif

@implementation HaylenFormFields {
#if TARGET_OS_OSX
    std::map<std::uint64_t, NSTextField*> views;
#else
    std::map<std::uint64_t, UITextField*> views;
#endif
    std::map<std::uint64_t, std::uint64_t> forms;
    std::map<std::uint64_t, std::string> published;
    std::vector<std::uint64_t> gone;
    BOOL applying;
}

#if !TARGET_OS_OSX
- (instancetype)init {
    self = [super init];
    [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(textChanged:) name:UITextFieldTextDidChangeNotification object:nil];
    return self;
}
#endif

#if !TARGET_OS_OSX
// The password service of iOS fills the field that edits and, of the other fields of the form, only those that are neither hidden nor transparent. So the field shows behind an empty mask, which lets nothing of it reach the screen, takes no touch and no focus, and stays out of accessibility, where the GUI describes the field.
+ (UITextField*)makeField {
    UITextField* field = [[UITextField alloc] initWithFrame:CGRectMake(0.0, 0.0, 1.0, 1.0)];
    field.maskView = [UIView new];
    field.userInteractionEnabled = NO;
    field.isAccessibilityElement = NO;
    field.accessibilityElementsHidden = YES;
    return field;
}
#endif

- (void)show:(std::span<const TextInput::Field>)fields editing:(std::uint64_t)edited {
    gone.clear();
    for (const auto& [field, view] : views) {
        const bool listed = std::ranges::any_of(fields, [&](const TextInput::Field& each) { return each.id == field && each.form != 0 && each.id != edited; });
        if (!listed) {
            gone.push_back(field);
        }
    }

    for (const std::uint64_t field : gone) {
        [self remove:field keepingText:NO];
    }

    for (const TextInput::Field& field : fields) {
        if (field.form != 0 && field.id != edited) {
            [self place:field];
        }
    }
}

// Every field of the form takes its text, the one that edits included, and the form leaves the view of the app with its values.
- (void)submit:(std::uint64_t)form fields:(std::span<const TextInput::Field>)fields {
    for (const TextInput::Field& field : fields) {
        if (field.form == form) {
            [self place:field];
        }
    }

    gone.clear();
    for (const auto& [field, owner] : forms) {
        if (owner == form) {
            gone.push_back(field);
        }
    }

    for (const std::uint64_t field : gone) {
        [self remove:field keepingText:YES];
    }
}

- (void)place:(const TextInput::Field&)field {
#if TARGET_OS_OSX
    NSView* host = ((__bridge NSWindow*)haylen::platform::NativeWindow::getHandle()).contentView;
    const BOOL secure = field.options.keyboard == TextInput::Keyboard::Password || field.options.contentType == TextInput::ContentType::Password || field.options.contentType == TextInput::ContentType::NewPassword;
    NSTextField* view = views[field.id];
    if (view != nil && [view isKindOfClass:NSSecureTextField.class] != secure) {
        [self remove:field.id keepingText:NO];
        view = nil;
    }

    if (view == nil) {
        view = secure ? [NSSecureTextField new] : [NSTextField new];
        view.hidden = YES;
        view.delegate = self;
        views[field.id] = view;
        [host addSubview:view];
    }

    // The view of the app counts from the bottom left, while the engine counts from the top left.
    const CGRect bounds = haylen::platform::apple::TextInput::toPoints(field.bounds);
    view.frame = NSMakeRect(bounds.origin.x, host.bounds.size.height - bounds.origin.y - bounds.size.height, std::max<CGFloat>(bounds.size.width, 1.0), std::max<CGFloat>(bounds.size.height, 1.0));
    view.contentType = [HaylenFieldEditor contentType:field.options.contentType];
#else
    UIView* host = ((__bridge UIWindow*)haylen::platform::NativeWindow::getHandle()).rootViewController.view;
    UITextField* view = views[field.id];
    if (view == nil) {
        view = [HaylenFormFields makeField];
        [view addTarget:self action:@selector(textChanged:) forControlEvents:UIControlEventEditingChanged];
        views[field.id] = view;
        [host addSubview:view];
    }

    const CGRect frame = haylen::platform::apple::TextInput::toPoints(field.bounds);
    view.frame = CGRectMake(frame.origin.x, frame.origin.y, std::max<CGFloat>(frame.size.width, 1.0), std::max<CGFloat>(frame.size.height, 1.0));
    [HaylenTextEditor configure:view options:field.options];
#endif
    forms[field.id] = field.form;
    std::string& text = published[field.id];
    if (text != field.text) {
        text = field.text;
        [self setText:view to:haylen::platform::apple::Strings::toNSString(text)];
    }
}

- (void)remove:(std::uint64_t)field keepingText:(BOOL)keeping {
    const auto found = views.find(field);
    if (!keeping) {
        [self setText:found->second to:@""];
    }

    [found->second removeFromSuperview];
    views.erase(found);
    forms.erase(field);
    published.erase(field);
}

#if TARGET_OS_OSX
- (void)setText:(NSTextField*)view to:(NSString*)text {
    applying = YES;
    view.stringValue = text;
    applying = NO;
}

- (void)controlTextDidChange:(NSNotification*)notification {
    [self report:static_cast<NSTextField*>(notification.object) text:static_cast<NSTextField*>(notification.object).stringValue];
}
#else
- (void)setText:(UITextField*)view to:(NSString*)text {
    applying = YES;
    view.text = text;
    applying = NO;
}

- (void)textChanged:(id)sender {
    UITextField* view = [sender isKindOfClass:NSNotification.class] ? static_cast<NSNotification*>(sender).object : sender;
    if ([view isKindOfClass:UITextField.class]) {
        [self report:view text:view.text != nil ? view.text : @""];
    }
}
#endif

// A value that the system put into a field that does not edit reaches the app whole, once.
- (void)report:(id)view text:(NSString*)text {
    const auto found = std::ranges::find_if(views, [view](const auto& entry) { return entry.second == view; });
    if (applying || found == views.end()) {
        return;
    }

    const std::uint64_t field = found->first;
    std::string value = haylen::platform::apple::Strings::toUtf8(text);
    std::string& last = published[field];
    if (value == last) {
        return;
    }

    last = value;
    BoundaryGuard::run(__func__, [&] { haylen::platform::apple::TextInput::autofill(field, std::move(value)); });
}

@end
