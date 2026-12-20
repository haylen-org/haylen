#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/math/Rect.hpp"

namespace haylen::platform {

// Text editing between the UI and the platform. The UI publishes the text field it focuses, and a platform that edits text natively, with a hidden field under the software keyboard and the input methods of the system, sends what the user types back as `TextEdited` and `TextAction` events the commands of its edit menu as `TextCommand` events and the values that the system fills into the fields of a form as `TextAutofilled` events on the frame thread. Rectangles are in framebuffer pixels and text ranges count code points. Platforms without a native field type through key and character events and keep the defaults of this class.
class TextInput {
  public:
    enum class Keyboard : std::uint8_t {
        Text,
        Multiline,
        Number,
        Decimal,
        Phone,
        Email,
        Url,
        Search,
        Password,
    };

    enum class ReturnKey : std::uint8_t {
        Default,
        Done,
        Go,
        Next,
        Search,
        Send,
    };

    enum class Capitalization : std::uint8_t {
        None,
        Sentences,
        Words,
        Characters,
    };

    // What a field holds, so the system offers to fill it and to keep what the person typed through its password and autofill services.
    enum class ContentType : std::uint8_t {
        None,
        Username,
        Password,
        NewPassword,
        OneTimeCode,
        Email,
        Phone,
        Name,
        GivenName,
        FamilyName,
        StreetAddress,
        PostalCode,
        City,
        Country,
        CreditCardNumber,
        CreditCardExpiration,
        CreditCardSecurityCode,
        Url,
    };

    // A command of the edit menu of the system, which the person picks as a `TextCommand` event.
    enum class EditCommand : std::uint8_t {
        Cut,
        Copy,
        Paste,
        SelectAll,
    };

    // What the user asks for with the return, tab and escape keys, or by closing the keyboard.
    enum class Action : std::uint8_t {
        Submit,
        Next,
        Cancel,
        Dismissed,
    };

    static constexpr std::array<std::pair<std::string_view, Keyboard>, 9> kKeyboards{{
        {"text", Keyboard::Text},
        {"multiline", Keyboard::Multiline},
        {"number", Keyboard::Number},
        {"decimal", Keyboard::Decimal},
        {"phone", Keyboard::Phone},
        {"email", Keyboard::Email},
        {"url", Keyboard::Url},
        {"search", Keyboard::Search},
        {"password", Keyboard::Password},
    }};
    static constexpr std::array<std::pair<std::string_view, ReturnKey>, 6> kReturnKeys{{
        {"default", ReturnKey::Default},
        {"done", ReturnKey::Done},
        {"go", ReturnKey::Go},
        {"next", ReturnKey::Next},
        {"search", ReturnKey::Search},
        {"send", ReturnKey::Send},
    }};
    static constexpr std::array<std::pair<std::string_view, Capitalization>, 4> kCapitalizations{{
        {"none", Capitalization::None},
        {"sentences", Capitalization::Sentences},
        {"words", Capitalization::Words},
        {"characters", Capitalization::Characters},
    }};

    static constexpr std::array<std::pair<std::string_view, ContentType>, 18> kContentTypes{{
        {"none", ContentType::None},
        {"username", ContentType::Username},
        {"password", ContentType::Password},
        {"newPassword", ContentType::NewPassword},
        {"oneTimeCode", ContentType::OneTimeCode},
        {"email", ContentType::Email},
        {"phone", ContentType::Phone},
        {"name", ContentType::Name},
        {"givenName", ContentType::GivenName},
        {"familyName", ContentType::FamilyName},
        {"streetAddress", ContentType::StreetAddress},
        {"postalCode", ContentType::PostalCode},
        {"city", ContentType::City},
        {"country", ContentType::Country},
        {"creditCardNumber", ContentType::CreditCardNumber},
        {"creditCardExpiration", ContentType::CreditCardExpiration},
        {"creditCardSecurityCode", ContentType::CreditCardSecurityCode},
        {"url", ContentType::Url},
    }};
    static constexpr std::array<std::pair<std::string_view, EditCommand>, 4> kEditCommands{{
        {"cut", EditCommand::Cut},
        {"copy", EditCommand::Copy},
        {"paste", EditCommand::Paste},
        {"selectAll", EditCommand::SelectAll},
    }};

    struct Options {
        Keyboard keyboard = Keyboard::Text;
        ReturnKey returnKey = ReturnKey::Default;
        Capitalization capitalization = Capitalization::Sentences;
        bool autocorrect = false;
        int maxLength = 0;
        ContentType contentType = ContentType::None;

        [[nodiscard]] bool operator==(const Options&) const noexcept = default;
    };

    // A field as the UI shows it. The revision grows whenever the UI itself changes the text or the selection, and a native field replaces its text only when the revision changes. A field of a form, whose id is not 0, is filled and kept with the other fields of its form. A field whose text is a window of the paragraphs of a longer document starts that window at the code point `windowStart` of the document.
    struct Field {
        std::uint64_t id = 0;
        std::uint64_t revision = 0;
        std::string text{};
        int selectionStart = 0;
        int selectionEnd = 0;
        math::Rect bounds{};
        math::Rect caret{};
        Options options{};
        std::uint64_t form = 0;
        int windowStart = 0;

        [[nodiscard]] bool operator==(const Field&) const = default;
    };

    // What a native field holds after the user edited it, with the revision it last received. A composition with a negative start is closed.
    struct Edit {
        std::uint64_t field = 0;
        std::uint64_t revision = 0;
        std::string text{};
        int selectionStart = 0;
        int selectionEnd = 0;
        int compositionStart = -1;
        int compositionEnd = -1;

        [[nodiscard]] bool isComposing() const noexcept {
            return compositionStart >= 0 && compositionEnd > compositionStart;
        }
    };

    // The field of the plain on-screen keyboard that `Window::setKeyboardVisible` opens. Its typing reaches the app as key and character events instead of a text field.
    static constexpr std::uint64_t kKeyboardField = 0;

    // The plain keyboard as a field: empty, without capitalization and in the corner of the screen, so no browser scrolls the page to show it.
    [[nodiscard]] static Field getKeyboardField() {
        const math::Rect corner{0.0F, 0.0F, 1.0F, 1.0F};
        return {.id = kKeyboardField, .bounds = corner, .caret = corner, .options = {.capitalization = Capitalization::None}};
    }

    virtual ~TextInput() = default;

    // Returns whether a native field edits the text, so the UI leaves character and editing keys to it.
    [[nodiscard]] virtual bool isNative() const noexcept {
        return false;
    }

    // Starts editing a field, or follows the field being edited when it moves or changes.
    virtual void edit(const Field&) {}

    // Ends editing and hides the keyboard.
    virtual void finish() {}

    // Lists the text fields on screen, so a platform that opens its keyboard only inside a user gesture can focus its native field as soon as one is tapped, and a platform that fills the fields of a form fills those of the form at once, each as a `TextAutofilled` event. Each field carries its current text, so the system reads what a form holds and keeps it once the form is sent. A press taps a field only while it travels less than `tapSlop` framebuffer pixels, as the UI decides.
    virtual void setVisibleFields(std::span<const Field>, float) {}

    // Tells the system that the person sent the form, so it offers to keep what the fields of the form hold. A system without such a service does nothing.
    virtual void submitForm(std::uint64_t) {}

    // Shows the edit menu of the system over the target with the commands that the field offers, and the command that the person picks comes back as a `TextCommand` event. Throws `core::ContractError` with `unsupported` where the system has no such menu, so the UI shows its own.
    virtual void showEditMenu(std::uint64_t field, const math::Rect& target, std::span<const EditCommand> commands);

    // Hides the edit menu of the system.
    virtual void hideEditMenu() {}
};

} // namespace haylen::platform
