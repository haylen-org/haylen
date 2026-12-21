#pragma once

#include <functional>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/platform/SystemAnswer.hpp"
#include "runtime/android/Jni.hpp"

namespace haylen::platform::android {

// The clipboard of the system, which the frame thread reads and writes through `dev.haylen.HaylenClipboard`. Android gives the clipboard to the app that has the focus without a prompt, and tells the person with a notice that the app pasted.
class Clipboard final {
  public:
    explicit Clipboard(std::shared_ptr<Jni> value);

    // A write answers unsupported while no activity exists or when Java fails.
    void write(std::string_view text, const std::function<void(SystemAnswer answer)>& callback);
    void read(const std::function<void(SystemAnswer answer, std::string text)>& callback);
    [[nodiscard]] std::string getText();

  private:
    std::shared_ptr<Jni> jni;
    Jni::Method setMethod;
    Jni::Method textMethod;
};

} // namespace haylen::platform::android
