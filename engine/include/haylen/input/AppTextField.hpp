#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/text/Buffer.hpp"
#include "haylen/text/Selection.hpp"

namespace haylen::input {

// A text field that the app draws itself, such as one of a GUI written in Lua, which edits through the native text input of the platform, with its on-screen keyboard and its input methods. One field edits at a time, and a text field of the UI that takes the focus takes the keyboard over. The field keeps the history of what the person typed, so an undo and a redo reach the app as an edit, unless the app keeps the history itself.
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

    explicit AppTextField(platform::TextInput& input) : textInput(input) {}
    AppTextField(const AppTextField&) = delete;
    AppTextField& operator=(const AppTextField&) = delete;
    ~AppTextField();

    // Starts editing or follows the field. The native field takes the text and the selection only when they differ from what the user typed last, so an app that shows the typed text back keeps a composition going. A text that the app changed itself, such as the one of another field that it draws, starts a new history.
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

    // Keeps what the user typed into the field at a time in seconds, which the app receives as a `TextEdited` event.
    void receive(const platform::TextInput::Edit& edit, double time);

    // Whether an action of a text field steps through the history that this field keeps, so the app hears the edit that `travel` returns in place of the action.
    [[nodiscard]] bool isStep(std::uint64_t id, platform::TextInput::Action action) const noexcept;

    // Takes back the last step of the person or brings it back, hands the native field the text, and returns the edit for the app, or nothing without a step.
    [[nodiscard]] std::optional<platform::TextInput::Edit> travel(platform::TextInput::Action action);

  private:
    // The selection from one code point of the text to another, in bytes.
    [[nodiscard]] static text::Selection toSelection(std::string_view value, int start, int end);

    // Forgets every step and starts again from the text.
    void startHistory(std::string_view value, int selectionStart, int selectionEnd);
    void record(const platform::TextInput::Edit& edit, double time);

    // Joins what an input method composes into one step.
    void setComposing(bool value);

    // Takes what the history can undo and redo into the options of the field, and tells whether that changed them.
    [[nodiscard]] bool offerHistory();

    platform::TextInput& textInput;
    platform::TextInput::Field field{.id = kField};
    text::Buffer steps;
    bool keepsHistory = false;
    bool composing = false;
    bool editing = false;
    bool takenOver = false;

    // Whether the native text input edits this field now.
    bool published = false;
};

} // namespace haylen::input
