#pragma once

#include <jni.h>

#include <cstdint>
#include <span>

#include "haylen/core/Json.hpp"
#include "haylen/platform/TextInput.hpp"

namespace haylen::platform {

// Text input of Android. The `HaylenTextInput` of the activity edits the focused field through a hidden `HaylenEditText` over its place on screen, which brings the software keyboard, the composing text of input methods, suggestions and keyboard actions, shows the fields on the screen to the autofill service of the system through `HaylenAutofill` and shows the floating edit menu of the system through `HaylenEditMenu`. Its UI thread reports back through JNI.
class AndroidTextInput final : public TextInput {
  public:
    // The text input of the process, which lives as long as it, since the system may still report edits while the process exits.
    [[nodiscard]] static TextInput& getShared();

    [[nodiscard]] bool isNative() const noexcept override {
        return true;
    }
    void edit(const Field& value) override;
    void finish() override;
    void setVisibleFields(std::span<const Field> fields, float tapSlop) override;
    void submitForm(std::uint64_t form) override;
    void showEditMenu(std::uint64_t field, const math::Rect& target, std::span<const EditCommand> commands) override;
    void hideEditMenu() override;

    // Whether the hidden field edits a text field of the UI, which then takes the keys of hardware keyboards itself.
    [[nodiscard]] static bool isEditing() noexcept {
        return edited != kKeyboardField;
    }

    // Entries of the Java side, which reach the running app on its next frame. Positions arrive in window pixels.
    static void receiveEdit(JNIEnv& env, jlong field, jlong revision, jbyteArray text, jint selectionStart, jint selectionEnd, jint compositionStart, jint compositionEnd);
    static void receiveAction(jlong field, jint action);
    static void receiveCommand(jlong field, jint command);
    static void receiveAutofill(JNIEnv& env, jlong field, jbyteArray text);
    static void receiveKeyboard(jint x, jint y, jint width, jint height);

  private:
    // A field in the pixels of the window, with what the system reads of it, and its content type and form as the numbers of their enums.
    [[nodiscard]] static core::Json toJson(const Field& value);

    // The text field of the UI that the hidden field edits, or the field of the plain keyboard while none does.
    static std::uint64_t edited;
};

} // namespace haylen::platform
