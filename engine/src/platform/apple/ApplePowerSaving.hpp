#pragma once

#include "platform/SystemObserver.hpp"
#include "platform/apple/AppleNotifications.hpp"

namespace haylen::platform {

// Follows the low power mode of the system through `NSProcessInfo`, on macOS, iOS, iPadOS, Mac Catalyst, tvOS and visionOS.
class ApplePowerSaving final : public SystemObserver {
  public:
    void observe() override;
    void stop() override;

  private:
    static void report();

    AppleNotifications notifications;
};

} // namespace haylen::platform
