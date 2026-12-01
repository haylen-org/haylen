#pragma once

#include <jni.h>

#include <cstdint>

#include "haylen/platform/TextInput.hpp"

namespace haylen::platform {

// Text input of Android. The `HaylenTextInput` of the activity edits the focused field through a hidden `HaylenEditText` over its place on screen, which brings the software keyboard, the composing text of input methods, suggestions and keyboard actions. Its UI thread reports back through JNI.
class AndroidTextInput final : public TextInput {
  public:
    // The text input of the process, which lives as long as it, since the system may still report edits while the process exits.
    [[nodiscard]] static TextInput& getShared();

    [[nodiscard]] bool isNative() const noexcept override {
        return true;
    }
    void edit(const Field& value) override;
    void finish() override;

    // Whether the hidden field edits a text field of the UI, which then takes the keys of hardware keyboards itself.
    [[nodiscard]] static bool isEditing() noexcept {
        return editing;
    }

    // Entries of the Java side, which reach the running app on its next frame. Positions arrive in window pixels.
    static void receiveEdit(JNIEnv& env, jlong field, jlong revision, jbyteArray text, jint selectionStart, jint selectionEnd, jint compositionStart, jint compositionEnd);
    static void receiveAction(jlong field, jint action);
    static void receiveKeyboard(jint x, jint y, jint width, jint height);

  private:
    static bool editing;
};

} // namespace haylen::platform
