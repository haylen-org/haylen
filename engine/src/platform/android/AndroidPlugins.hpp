#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "platform/android/AndroidJni.hpp"

namespace haylen::platform {

// The plugins of the process whose native part runs in Java, which `dev.haylen.HaylenPlugins` loads when the process starts, before any activity loads the native library, so their list is final once the library loaded.
class AndroidPlugins final {
  public:
    explicit AndroidPlugins(std::shared_ptr<AndroidJni> value);

    // The ids of the plugins whose native part the process loaded, none when Java failed to tell them.
    [[nodiscard]] const std::vector<std::string>& getIds() const noexcept {
        return ids;
    }

    // Hands the JSON report of the error that stopped the app to the plugins.
    void reportError(std::string_view reportJson);

  private:
    std::shared_ptr<AndroidJni> jni;
    AndroidJni::Method reportErrorMethod;
    std::vector<std::string> ids;
};

} // namespace haylen::platform
