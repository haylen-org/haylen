#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::platform {

// Text editing between the UI and the platform. The UI publishes the text field it focuses, and a platform that edits text natively, with a hidden field under the software keyboard and the input methods of the system, sends what the user types back as `TextEdited` and `TextAction` events, the commands of its edit menu as `TextCommand` events and the values that the system fills into the fields of a form as `TextAutofilled` events on the frame thread. Rectangles are in framebuffer pixels and text ranges count code points. Platforms without a native field type through key and character events and keep the defaults of this class.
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

    // What the user asks for with the return, tab and escape keys, or by closing the keyboard, where tab moves to the next field and tab with shift to the one before, and, while the field chooses, with the arrow keys that move in the list of choices at the caret and the return and tab keys that accept the chosen one. A field that leaves the moves between its rows to the UI asks for them too, each one to move the caret or to extend the selection: to the row above or below, to the left or the right end of the row, to its start or its end, and by a page. The keys, the gestures and the menus of the system that undo and redo ask every field for them, since the UI keeps the history of the text.
    enum class Action : std::uint8_t {
        Submit,
        Next,
        Cancel,
        Dismissed,
        PreviousChoice,
        NextChoice,
        Choose,
        MoveRowUp,
        MoveRowDown,
        MoveRowLeft,
        MoveRowRight,
        MoveRowStart,
        MoveRowEnd,
        MovePageUp,
        MovePageDown,
        ExtendRowUp,
        ExtendRowDown,
        ExtendRowLeft,
        ExtendRowRight,
        ExtendRowStart,
        ExtendRowEnd,
        ExtendPageUp,
        ExtendPageDown,
        Previous,
        Undo,
        Redo,
    };

    struct Options {
        Keyboard keyboard = Keyboard::Text;
        ReturnKey returnKey = ReturnKey::Default;
        Capitalization capitalization = Capitalization::Sentences;
        bool autocorrect = false;
        int maxLength = 0;
        ContentType contentType = ContentType::None;

        // Whether the UI shows a list of choices at the caret, such as the suggestions of a code editor, so the field leaves the arrow keys, the return key and the tab key to it.
        bool choosing = false;

        // Whether the UI moves the caret between the rows of the text, which wrap where the UI wraps them and not where the hidden native field does, so the field leaves the keys that depend on rows to it.
        bool rowMoves = false;

        // Whether the UI has an edit of the field to take back or to bring back, which the menus and the gestures of the system offer. The native field keeps no steps of its own.
        bool canUndo = false;
        bool canRedo = false;

        [[nodiscard]] bool operator==(const Options&) const noexcept = default;
    };

    // A field as the UI shows it. The revision grows whenever the UI itself changes the text or the selection, and a native field replaces its text only when the revision changes. The selection runs from its start to its end, and a backward one was extended from its end, so its start is the end that moves next. A field of a form, whose id is not 0, is filled and kept with the other fields of its form. A field whose text is a window of the paragraphs of a longer document starts that window at the code point `windowStart` of the document.
    struct Field {
        std::uint64_t id = 0;
        std::uint64_t revision = 0;
        std::string text{};
        int selectionStart = 0;
        int selectionEnd = 0;
        bool selectionBackward = false;
        math::Rect2D bounds{};
        math::Rect2D caret{};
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
        const math::Rect2D corner{0.0F, 0.0F, 1.0F, 1.0F};
        return {.id = kKeyboardField, .bounds = corner, .caret = corner, .options = {.capitalization = Capitalization::None}};
    }

    virtual ~TextInput() = default;

    // Returns whether a native field edits the text, so the UI leaves character and editing keys to it.
    [[nodiscard]] virtual bool isNative() const noexcept {
        return false;
    }

    // Returns whether the fields of the system open with the caret after their text when a key, a gamepad or a remote opens them, as on a TV, so a letter joins the text instead of replacing it.
    [[nodiscard]] virtual bool isOpenedAtEnd() const noexcept {
        return false;
    }

    // Starts editing a field, or follows the field being edited when it moves or changes.
    virtual void edit(const Field&) {}

    // Ends editing and hides the keyboard.
    virtual void finish() {}

    // Returns the id of the field that edits from its edit until its finish, or 0 while no field edits, so an editor tells whether another editor took the input from it.
    [[nodiscard]] virtual std::uint64_t getEditedField() const noexcept {
        return 0;
    }

    // Lists the text fields on screen, so a platform that opens its keyboard only inside a user gesture can focus its native field as soon as one is tapped, and a platform that fills the fields of a form fills those of the form at once, each as a `TextAutofilled` event. Each field carries its current text, so the system reads what a form holds and keeps it once the form is sent. A press taps a field only while it travels less than `tapSlop` framebuffer pixels, as the UI decides.
    virtual void setVisibleFields(std::span<const Field>, float) {}

    // Tells the system that the person sent the form, so it offers to keep what the fields of the form hold. A system without such a service does nothing.
    virtual void submitForm(std::uint64_t) {}

    // Shows the edit menu of the system over the target with the commands that the field offers, and the command that the person picks comes back as a `TextCommand` event. Throws `core::ContractError` with `unsupported` where the system has no such menu, so the UI shows its own.
    virtual void showEditMenu(std::uint64_t field, const math::Rect2D& target, std::span<const EditCommand> commands);

    virtual void hideEditMenu() {}
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::TextInput::Keyboard> : EnumTable<haylen::platform::TextInput::Keyboard> {
    static constexpr std::array<Entry, 9> kNames{{
        {"text", Value::Text},
        {"multiline", Value::Multiline},
        {"number", Value::Number},
        {"decimal", Value::Decimal},
        {"phone", Value::Phone},
        {"email", Value::Email},
        {"url", Value::Url},
        {"search", Value::Search},
        {"password", Value::Password},
    }};
};

template <> struct EnumNames<haylen::platform::TextInput::ReturnKey> : EnumTable<haylen::platform::TextInput::ReturnKey> {
    static constexpr std::array<Entry, 6> kNames{{
        {"default", Value::Default},
        {"done", Value::Done},
        {"go", Value::Go},
        {"next", Value::Next},
        {"search", Value::Search},
        {"send", Value::Send},
    }};
};

template <> struct EnumNames<haylen::platform::TextInput::Capitalization> : EnumTable<haylen::platform::TextInput::Capitalization> {
    static constexpr std::array<Entry, 4> kNames{{
        {"none", Value::None},
        {"sentences", Value::Sentences},
        {"words", Value::Words},
        {"characters", Value::Characters},
    }};
};

template <> struct EnumNames<haylen::platform::TextInput::ContentType> : EnumTable<haylen::platform::TextInput::ContentType> {
    static constexpr std::array<Entry, 18> kNames{{
        {"none", Value::None},
        {"username", Value::Username},
        {"password", Value::Password},
        {"newPassword", Value::NewPassword},
        {"oneTimeCode", Value::OneTimeCode},
        {"email", Value::Email},
        {"phone", Value::Phone},
        {"name", Value::Name},
        {"givenName", Value::GivenName},
        {"familyName", Value::FamilyName},
        {"streetAddress", Value::StreetAddress},
        {"postalCode", Value::PostalCode},
        {"city", Value::City},
        {"country", Value::Country},
        {"creditCardNumber", Value::CreditCardNumber},
        {"creditCardExpiration", Value::CreditCardExpiration},
        {"creditCardSecurityCode", Value::CreditCardSecurityCode},
        {"url", Value::Url},
    }};
};

template <> struct EnumNames<haylen::platform::TextInput::EditCommand> : EnumTable<haylen::platform::TextInput::EditCommand> {
    static constexpr std::array<Entry, 4> kNames{{
        {"cut", Value::Cut},
        {"copy", Value::Copy},
        {"paste", Value::Paste},
        {"selectAll", Value::SelectAll},
    }};
};

template <> struct EnumNames<platform::TextInput::Action> : EnumTable<platform::TextInput::Action> {
    static constexpr std::array<Entry, 26> kNames{{
        {"submit", Value::Submit}, {"next", Value::Next}, {"cancel", Value::Cancel}, {"dismissed", Value::Dismissed}, {"previousChoice", Value::PreviousChoice}, {"nextChoice", Value::NextChoice}, {"choose", Value::Choose}, {"moveRowUp", Value::MoveRowUp}, {"moveRowDown", Value::MoveRowDown}, {"moveRowLeft", Value::MoveRowLeft}, {"moveRowRight", Value::MoveRowRight}, {"moveRowStart", Value::MoveRowStart}, {"moveRowEnd", Value::MoveRowEnd}, {"movePageUp", Value::MovePageUp}, {"movePageDown", Value::MovePageDown}, {"extendRowUp", Value::ExtendRowUp}, {"extendRowDown", Value::ExtendRowDown}, {"extendRowLeft", Value::ExtendRowLeft}, {"extendRowRight", Value::ExtendRowRight}, {"extendRowStart", Value::ExtendRowStart}, {"extendRowEnd", Value::ExtendRowEnd}, {"extendPageUp", Value::ExtendPageUp}, {"extendPageDown", Value::ExtendPageDown}, {"previous", Value::Previous}, {"undo", Value::Undo}, {"redo", Value::Redo},
    }};
};

} // namespace haylen::core
