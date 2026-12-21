#include "platform/android/AndroidClipboard.hpp"

#include <optional>
#include <utility>

#include "haylen/core/Json.hpp"

namespace haylen::platform {

AndroidClipboard::AndroidClipboard(std::shared_ptr<AndroidJni> value) : jni(std::move(value)) {
    const jclass clipboard = jni->findClass("dev/haylen/HaylenClipboard");
    setMethod = jni->findMethod(clipboard, "set", "([B)[B");
    textMethod = jni->findMethod(clipboard, "text", "()[B");
}

void AndroidClipboard::write(std::string_view text, const std::function<void(SystemAnswer answer)>& callback) {
    JNIEnv& env = jni->getEnv();
    std::optional<std::string> answer;
    {
        const JavaLocalRef bytes = AndroidJni::toBytes(env, text);
        answer = jni->callText(setMethod, {{.l = bytes.get()}});
    }

    if (!answer) {
        callback({.state = SystemAnswer::State::Unsupported, .message = "The clipboard could not be written, because Java failed."});
        return;
    }

    callback(SystemAnswer::fromJson(core::Json::parse(*answer, nullptr, false)));
}

void AndroidClipboard::read(const std::function<void(SystemAnswer answer, std::string text)>& callback) {
    callback({.state = SystemAnswer::State::Granted}, getText());
}

std::string AndroidClipboard::getText() {
    return jni->callText(textMethod).value_or(std::string());
}

} // namespace haylen::platform
