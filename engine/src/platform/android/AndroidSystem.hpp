#pragma once

#include <memory>

#include "haylen/platform/SystemInfo.hpp"
#include "platform/android/AndroidJni.hpp"

namespace haylen::platform {

// What Android tells about the device through `dev.haylen.HaylenSystem`, which `AndroidDeviceInfo` reads.
class AndroidSystem final {
  public:
    explicit AndroidSystem(std::shared_ptr<AndroidJni> value);

    // The device reports nothing when Java fails, so every value of the info stays unknown.
    [[nodiscard]] SystemInfo getInfo();

  private:
    std::shared_ptr<AndroidJni> jni;
    AndroidJni::Method infoMethod;
};

} // namespace haylen::platform
