#pragma once

#include <cstdint>
#include <memory>

#include "haylen/platform/ScreenRequest.hpp"
#include "runtime/android/Jni.hpp"

namespace haylen::platform::android {

// The screens of plugins on Android, which `dev.haylen.HaylenScreens` opens over the activity and ends through the screen relay.
class Screens final {
  public:
    explicit Screens(std::shared_ptr<Jni> value);

    // Opens the screen of a plugin. A screen that Java never took fails at once.
    void open(const ScreenRequest& request);
    void cancel(std::uint64_t id);

  private:
    std::shared_ptr<Jni> jni;
    Jni::Method openMethod;
    Jni::Method cancelMethod;
};

} // namespace haylen::platform::android
