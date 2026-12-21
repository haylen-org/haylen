#pragma once

#include <cstdint>
#include <memory>

#include "haylen/platform/ScreenRequest.hpp"
#include "platform/android/AndroidJni.hpp"

namespace haylen::platform {

// The screens of plugins on Android, which `dev.haylen.HaylenScreens` opens over the activity and ends through the screen relay.
class AndroidScreens final {
  public:
    explicit AndroidScreens(std::shared_ptr<AndroidJni> value);

    // Opens the screen of a plugin. A screen that Java never took fails at once.
    void open(const ScreenRequest& request);
    void cancel(std::uint64_t id);

  private:
    std::shared_ptr<AndroidJni> jni;
    AndroidJni::Method openMethod;
    AndroidJni::Method cancelMethod;
};

} // namespace haylen::platform
