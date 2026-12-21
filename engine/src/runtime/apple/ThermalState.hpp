#pragma once

#include "runtime/SystemObserver.hpp"
#include "runtime/apple/Notifications.hpp"

namespace haylen::platform::apple {

// Follows how hot the device runs through the thermal state of `NSProcessInfo`, on macOS, iOS, iPadOS, Mac Catalyst, tvOS and visionOS.
class ThermalState final : public SystemObserver {
  public:
    void observe() override;
    void stop() override;

  private:
    static void report();

    Notifications notifications;
};

} // namespace haylen::platform::apple
