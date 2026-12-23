#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/TextInput.hpp"

namespace haylen::input {

// A text field that the app draws itself, such as one of a GUI written in Lua, which edits through the native text input of the platform, with its on-screen keyboard and its input methods. One field edits at a time, and a text field of the UI that takes the focus takes the keyboard over.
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
    };

    explicit AppTextField(platform::TextInput& input) : textInput(input) {}
    AppTextField(const AppTextField&) = delete;
    AppTextField& operator=(const AppTextField&) = delete;
    ~AppTextField();

    // Starts editing or follows the field. The native field takes the text and the selection only when they differ from what the user typed last, so an app that shows the typed text back keeps a composition going.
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

    // Keeps what the user typed into the field, which the app receives as a `TextEdited` event.
    void receive(const platform::TextInput::Edit& edit);

  private:
    platform::TextInput& textInput;
    platform::TextInput::Field field{.id = kField};
    bool editing = false;
    bool takenOver = false;

    // Whether the native text input edits this field now.
    bool published = false;
};

} // namespace haylen::input
