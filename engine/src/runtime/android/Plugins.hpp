#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "runtime/android/Jni.hpp"

namespace haylen::platform::android {

// The plugins of the process whose native part runs in Java, which `dev.haylen.HaylenPlugins` loads when the process starts, before any activity loads the native library, so their list is final once the library loaded.
class Plugins final {
  public:
    explicit Plugins(std::shared_ptr<Jni> value);

    // The ids of the plugins whose native part the process loaded, none when Java failed to tell them.
    [[nodiscard]] const std::vector<std::string>& getIds() const noexcept {
        return ids;
    }

    // Hands the JSON report of the error that stopped the app to the plugins.
    void reportError(std::string_view reportJson);

    // Tells the plugins that the app of the process ended for good, which stops them on the main thread unless an activity or a hold started the app again meanwhile.
    void stop();

  private:
    std::shared_ptr<Jni> jni;
    Jni::Method reportErrorMethod;
    Jni::Method stopMethod;
    std::vector<std::string> ids;
};

} // namespace haylen::platform::android
