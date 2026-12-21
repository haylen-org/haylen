#include "runtime/android/Clipboard.hpp"

#include <optional>
#include <utility>

#include "haylen/core/Json.hpp"

namespace haylen::platform::android {

Clipboard::Clipboard(std::shared_ptr<Jni> value) : jni(std::move(value)) {
    const jclass clipboard = jni->findClass("dev/haylen/HaylenClipboard");
    setMethod = jni->findMethod(clipboard, "set", "([B)[B");
    textMethod = jni->findMethod(clipboard, "text", "()[B");
}

void Clipboard::write(std::string_view text, const std::function<void(SystemAnswer answer)>& callback) {
    JNIEnv& env = jni->getEnv();
    std::optional<std::string> answer;
    {
        const JavaLocalRef bytes = Jni::toBytes(env, text);
        answer = jni->callText(setMethod, {{.l = bytes.get()}});
    }

    if (!answer) {
        callback({.state = SystemAnswer::State::Unsupported, .message = "The clipboard could not be written, because Java failed."});
        return;
    }

    callback(SystemAnswer::fromJson(core::Json::parse(*answer, nullptr, false)));
}

void Clipboard::read(const std::function<void(SystemAnswer answer, std::string text)>& callback) {
    callback({.state = SystemAnswer::State::Granted}, getText());
}

std::string Clipboard::getText() {
    return jni->callText(textMethod).value_or(std::string());
}

} // namespace haylen::platform::android
