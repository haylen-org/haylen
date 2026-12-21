#pragma once

#include "platform/SystemObserver.hpp"
#include "platform/apple/AppleNotifications.hpp"

namespace haylen::platform {

// Follows how hot the device runs through the thermal state of `NSProcessInfo`, on macOS, iOS, iPadOS, Mac Catalyst, tvOS and visionOS.
class AppleThermalState final : public SystemObserver {
  public:
    void observe() override;
    void stop() override;

  private:
    static void report();

    AppleNotifications notifications;
};

} // namespace haylen::platform
