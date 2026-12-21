#pragma once

#include <memory>

#include "haylen/platform/SystemInfo.hpp"
#include "runtime/android/Jni.hpp"

namespace haylen::platform::android {

// What Android tells about the device through `dev.haylen.HaylenSystem`, which `DeviceInfo` reads.
class System final {
  public:
    explicit System(std::shared_ptr<Jni> value);

    // The device reports nothing when Java fails, so every value of the info stays unknown.
    [[nodiscard]] SystemInfo getInfo();

  private:
    std::shared_ptr<Jni> jni;
    Jni::Method infoMethod;
};

} // namespace haylen::platform::android
