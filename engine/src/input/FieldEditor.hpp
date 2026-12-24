#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

#include "haylen/input/Key.hpp"
#include "haylen/input/KeyModifiers.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/text/Document.hpp"
#include "input/FieldAnswer.hpp"
#include "text/Editing.hpp"

namespace haylen::platform {
class System;
}

namespace haylen::input {

// Edits one text field that its owner draws, an app or a plugin, through the text input of the platform. A native field edits the text itself, and elsewhere the editor edits it from the characters and the keys of the window, with the conventions of the keys of the system, so the owner hears the same edits and actions on every platform. The editor keeps the one history of the field, unless its owner keeps it.
class FieldEditor final {
  public:
    // A key that went down.
    struct Press {
        Key key = Key::Unknown;
        KeyModifiers modifiers{};
        bool repeat = false;

        // Whether the app or a plugin posted the key, which no native field ever sees.
        bool posted = false;
    };

    explicit FieldEditor(platform::TextInput& textInput) noexcept : input(textInput) {}

    // The field as its owner and the native field have it.
    [[nodiscard]] const platform::TextInput::Field& getField() const noexcept {
        return field;
    }

    // Whether the text input of the platform edits this field, and no other one took it.
    [[nodiscard]] bool isHeld() const noexcept;

    // Takes a field whose text no step of the history goes back from. An owner that keeps the history tells its steps in the options of the field.
    void begin(platform::TextInput::Field value, bool ownerKeepsHistory);

    // Takes the field again after its owner moved it or changed its options, and with `changed` its text or its selection too. A new text is an edit that the history takes back.
    void follow(platform::TextInput::Field value, bool ownerKeepsHistory, bool changed, double time);

    // Hands the platform the field, and with a new revision when the native field may have missed its text.
    void publish();
    void publishAgain();

    // Forgets the text and every step.
    void clear();

    // Takes an edit of the native field, whose text the owner hears as it is.
    void take(const platform::TextInput::Edit& edit, double time);

    // Takes an action of the native field. An undo and a redo step through the history that the editor keeps, and every other action is for the owner.
    [[nodiscard]] FieldAnswer act(platform::TextInput::Action action, double time);

    // Types a character of the window, or a posted one.
    [[nodiscard]] FieldAnswer type(char32_t character, bool posted, double time);

    // Takes a key of the window, or a posted one. The keys that leave the field, choose or move between the rows for its owner become the actions with which a native field reports them.
    [[nodiscard]] FieldAnswer press(const Press& press, platform::System& system, double time);

  private:
    using Unit = text::Document::Unit;

    [[nodiscard]] static text::Editing::Options toOptions(const platform::TextInput::Options& options) noexcept;

    // Puts the caret and the selection where the field has them, which leaves the direction of a selection that the person extended as it is unless the owner tells one.
    void select();

    [[nodiscard]] static bool types(const Press& press) noexcept;

    // The action of a key that leaves the text alone, such as the return key of a field of one line, or nothing.
    [[nodiscard]] std::optional<platform::TextInput::Action> findAction(const Press& press) const noexcept;

    // Takes what an edit made here changed into the field, which the platform and the owner then hear.
    [[nodiscard]] FieldAnswer answer(const text::Editing::Result& result);
    void readSelection();

    // Takes what the history can undo and redo into the options of the field, and tells whether that changed them.
    bool offerHistory() noexcept;

    platform::TextInput& input;
    platform::TextInput::Field field;
    text::Editing editing;
    std::uint64_t revision = 0;
    bool keepsHistory = true;
};

} // namespace haylen::input
