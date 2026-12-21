#pragma once

#include <string>

#include "runtime/web/SystemObserver.hpp"

namespace haylen::platform::web {

// Follows the time zone of `Intl`, which the page reads again whenever it becomes visible or its window takes the focus, since browsers announce no change of the zone.
class TimeZone final : public SystemObserver {
  public:
    TimeZone();

    static void report(std::string zone);
};

} // namespace haylen::platform::web
