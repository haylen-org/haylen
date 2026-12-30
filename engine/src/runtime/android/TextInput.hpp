#pragma once

#include <jni.h>

#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

#include "haylen/core/Json.hpp"
#include "haylen/platform/TextInput.hpp"
#include "runtime/android/Jni.hpp"

namespace haylen::platform::android {

// Text input of Android. The `dev.haylen.HaylenTextInput` of the activity edits the focused field through a hidden `HaylenEditText` over its place on screen, which brings the software keyboard, the composing text of input methods, suggestions and keyboard actions, shows the fields on the screen to the autofill service of the system through `HaylenAutofill` and shows the floating edit menu of the system through `HaylenEditMenu`. The text input service and the runtime hold it for the process, and its UI thread reports back through JNI.
class TextInput final : public platform::TextInput {
  public:
    explicit TextInput(std::shared_ptr<Jni> value);

    [[nodiscard]] bool isNative() const noexcept override {
        return true;
    }

    // A field of Android puts the caret after its text as it takes the focus, and on a TV, whose person types with the remote, the fields of the UI open the same way.
    [[nodiscard]] bool isOpenedAtEnd() const noexcept override;
    void edit(const Field& value) override;
    void finish() override;
    void setVisibleFields(std::span<const Field> fields, float tapSlop) override;
    void submitForm(std::uint64_t form) override;
    void showEditMenu(std::uint64_t field, const math::Rect2D& target, std::span<const EditCommand> commands) override;
    void hideEditMenu() override;

    // Whether the hidden field edits a text field of the UI, which then takes the keys of hardware keyboards itself.
    [[nodiscard]] bool isEditing() const noexcept {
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
    std::uint64_t edited = kKeyboardField;

    std::shared_ptr<Jni> jni;
    Jni::Method editMethod;
    Jni::Method finishMethod;
    Jni::Method setVisibleFieldsMethod;
    Jni::Method submitFormMethod;
    Jni::Method showEditMenuMethod;
    Jni::Method hideEditMenuMethod;

    // Hands Java a JSON text through a method that takes it as UTF-8 bytes.
    void callWithText(const Jni::Method& method, std::string_view text);
};

} // namespace haylen::platform::android
