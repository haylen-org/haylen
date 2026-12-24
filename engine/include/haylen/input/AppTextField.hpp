#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/input/Key.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/TextInput.hpp"

namespace haylen::platform {
class System;
}

namespace haylen::input {

struct FieldAnswer;
class FieldEditor;

// A text field that the app draws itself, such as one of a GUI written in Lua, which edits through the text input of the platform, with its on-screen keyboard and its input methods. Where the platform has no native field, the field edits its text itself from the characters and the keys of the window, so the app hears the same edits and actions everywhere. One field edits at a time, and a text field of the UI that takes the focus takes the keyboard over. The field keeps the history of what the person typed, so an undo and a redo reach the app as an edit, unless the app keeps the history itself.
class AppTextField final {
  public:
    static constexpr std::string_view kService = "haylen.input.AppTextField";

    // The id of the field in text events, which no field of the UI takes.
    static constexpr std::uint64_t kField = 1ULL << 32U;

    // What the app shows: the text, the selection in code points and the place of the field in framebuffer pixels.
    struct State {
        std::string text;
        int selectionStart = 0;
        int selectionEnd = 0;
        bool selectionBackward = false;
        math::Rect2D bounds{};
        platform::TextInput::Options options{};

        // Whether the app keeps the history of the field, so `canUndo` and `canRedo` of the options tell its steps and it hears the undo and the redo of the person as actions. The field fills both itself otherwise.
        bool keepsHistory = false;
    };

    explicit AppTextField(platform::TextInput& input);
    AppTextField(const AppTextField&) = delete;
    AppTextField& operator=(const AppTextField&) = delete;
    ~AppTextField();

    // Starts editing or follows the field. The platform takes the text and the selection only when they differ from what the user typed last, so an app that shows the typed text back keeps a composition going. A text that the app changed itself, such as the one of another field that it draws, starts a new history.
    void edit(State state);
    void finish();

    // Gives the native field the text of the app again, for when the app missed what the user typed.
    void publishAgain();

    // Whether the field of the app edits, which it does not while a text field of the UI holds the keyboard.
    [[nodiscard]] bool isEditing() const noexcept {
        return editing && !takenOver;
    }

    // Tells the field whether a text field of the UI holds the native text input. The field of the app keeps what the app gives it meanwhile and takes the keyboard back once the UI lets go.
    void setTakenOver(bool value);

    // Takes an input of the player at a time in seconds, and returns what the app and the GUIs hear in its place: the input itself unless the field takes it, the edit or the action that the field makes of it, or null for nothing. The event lasts until the next call.
    [[nodiscard]] const platform::Event* hear(const platform::Event& event, platform::System& system, double time);

  private:
    // Whether the field edits and holds the text input, which a field of the UI or of a plugin may have taken.
    [[nodiscard]] bool isHeld() const noexcept;
    [[nodiscard]] const platform::Event* hearKey(const platform::Event& event, platform::System& system, double time);

    // Turns what the field did with an input into the event that the app hears.
    [[nodiscard]] const platform::Event* answer(const platform::Event& event, FieldAnswer made);

    platform::TextInput& textInput;
    std::unique_ptr<FieldEditor> editor;
    platform::Event heard;

    // The keys that the field took as they went down, whose release it takes too, also once it ended.
    std::vector<Key> heldKeys;
    bool keepsHistory = false;
    bool editing = false;
    bool takenOver = false;

    // Whether the native text input edits this field now.
    bool published = false;
};

} // namespace haylen::input
