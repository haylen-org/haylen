#pragma once

#include "platform/SystemObserver.hpp"
#include "platform/apple/AppleNotifications.hpp"

namespace haylen::platform {

// Follows the time zone of the system and reports it as its IANA name.
class AppleTimeZone final : public SystemObserver {
  public:
    void observe() override;
    void stop() override;

  private:
    static void report();

    AppleNotifications notifications;
};

} // namespace haylen::platform
