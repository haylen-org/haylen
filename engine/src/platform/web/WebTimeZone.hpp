#pragma once

#include <string>

#include "platform/web/WebSystemObserver.hpp"

namespace haylen::platform {

// Follows the time zone of `Intl`, which the page reads again whenever it becomes visible or its window takes the focus, since browsers announce no change of the zone.
class WebTimeZone final : public WebSystemObserver {
  public:
    WebTimeZone();

    static void report(std::string zone);
};

} // namespace haylen::platform
