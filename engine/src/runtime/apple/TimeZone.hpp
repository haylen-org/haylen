#pragma once

#include "runtime/SystemObserver.hpp"
#include "runtime/apple/Notifications.hpp"

namespace haylen::platform::apple {

// Follows the time zone of the system and reports it as its IANA name.
class TimeZone final : public SystemObserver {
  public:
    void observe() override;
    void stop() override;

  private:
    static void report();

    Notifications notifications;
};

} // namespace haylen::platform::apple
