#pragma once

#include "runtime/SystemObserver.hpp"
#include "runtime/apple/Notifications.hpp"

namespace haylen::platform::apple {

// Follows the low power mode of the system through `NSProcessInfo`, on macOS, iOS, iPadOS, Mac Catalyst, tvOS and visionOS.
class PowerSaving final : public SystemObserver {
  public:
    void observe() override;
    void stop() override;

  private:
    static void report();

    Notifications notifications;
};

} // namespace haylen::platform::apple
