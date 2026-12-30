#pragma once

#import <CoreGraphics/CoreGraphics.h>
#import <Foundation/Foundation.h>
#include <TargetConditionals.h>

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/platform/TextInput.hpp"

#if TARGET_OS_OSX
@class HaylenFieldEditor;
#else
@class HaylenTextEditor;
#endif
@class HaylenFormFields;

namespace haylen::platform::apple {

// Text input of Apple platforms. A hidden native view edits the focused field: an NSTextView on macOS, which brings marked text, dead keys, the emoji picker and dictation, and a UITextField or UITextView on iOS, tvOS and Mac Catalyst, which brings the software keyboard as well. The content type of a field reaches that view, so the password and autofill services of the system offer to fill it. The edit menu of the system is an `NSMenu` on macOS and a `UIEditMenuInteraction` on iOS and visionOS, while UIKit presents no edit menu of an app on tvOS and Mac Catalyst.
class TextInput final : public platform::TextInput {
  public:
    TextInput();

    [[nodiscard]] bool isNative() const noexcept override {
        return true;
    }
#if TARGET_OS_TV
    // The fullscreen keyboard of the system covers the field and shows its text with the caret after it, and no selection.
    [[nodiscard]] bool isOpenedAtEnd() const noexcept override {
        return true;
    }
#endif
    void edit(const Field& field) override;
    void finish() override;
    void setVisibleFields(std::span<const Field> fields, float tapSlop) override;
    void submitForm(std::uint64_t form) override;
#if !TARGET_OS_TV && !TARGET_OS_MACCATALYST
    void showEditMenu(std::uint64_t field, const math::Rect2D& target, std::span<const EditCommand> commands) override;
    void hideEditMenu() override;
#endif

#if TARGET_OS_TV
    // Whether the keyboard of the Apple TV stands over the app for the field that edits, or is about to come, and takes the presses of the controllers and of the remote.
    [[nodiscard]] bool isKeyboardUp() const noexcept;

    // Whether that keyboard is on its way out, while UIKit still gives it every press.
    [[nodiscard]] bool isKeyboardLeaving() const noexcept;

    // Ends an edit whose keyboard left or never came, which the runtime checks after every frame.
    void followKeyboard();
#endif

    // Converts between the UTF-16 offsets of Foundation and the code points of the engine.
    [[nodiscard]] static int toCodePoints(NSString* text, NSUInteger offset) noexcept;
    [[nodiscard]] static NSUInteger toUtf16(NSString* text, int codePoints) noexcept;

    // Sends what the native view holds, with the marked text of the input method, and its actions to the engine, which receives them on its next frame.
    static void report(std::uint64_t field, std::uint64_t revision, NSString* text, NSRange selection, NSRange marked);
    static void act(std::uint64_t field, Action action);
    static void command(std::uint64_t field, EditCommand command);
    static void autofill(std::uint64_t field, std::string text);

    // The action of the responder chain that carries out a command of the edit menu.
    [[nodiscard]] static SEL getSelector(EditCommand command) noexcept;

    // Converts a rectangle between the framebuffer pixels of the engine and the points of the view of the app.
    [[nodiscard]] static CGRect toPoints(const math::Rect2D& rect) noexcept;
    [[nodiscard]] static math::Rect2D toPixels(CGRect rect) noexcept;

  private:
#if TARGET_OS_OSX
    HaylenFieldEditor* editor;
#else
    HaylenTextEditor* editor;
#endif
    HaylenFormFields* formFields;

    // The fields on the screen and the field that edits, which the fields of forms leave out.
    std::vector<Field> visible;
    std::uint64_t edited = kKeyboardField;
};

} // namespace haylen::platform::apple
