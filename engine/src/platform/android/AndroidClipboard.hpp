#pragma once

#include <functional>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/platform/SystemAnswer.hpp"
#include "platform/android/AndroidJni.hpp"

namespace haylen::platform {

// The clipboard of the system, which the frame thread reads and writes through `dev.haylen.HaylenClipboard`. Android gives the clipboard to the app that has the focus without a prompt, and tells the person with a notice that the app pasted.
class AndroidClipboard final {
  public:
    explicit AndroidClipboard(std::shared_ptr<AndroidJni> value);

    // A write answers unsupported while no activity exists or when Java fails.
    void write(std::string_view text, const std::function<void(SystemAnswer answer)>& callback);
    void read(const std::function<void(SystemAnswer answer, std::string text)>& callback);
    [[nodiscard]] std::string getText();

  private:
    std::shared_ptr<AndroidJni> jni;
    AndroidJni::Method setMethod;
    AndroidJni::Method textMethod;
};

} // namespace haylen::platform
