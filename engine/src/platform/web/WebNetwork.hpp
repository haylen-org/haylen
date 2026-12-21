#pragma once

#include "platform/web/WebSystemObserver.hpp"

namespace haylen::platform {

// Follows whether the browser reaches a network, through `navigator.onLine` and the `online` and `offline` events of the page.
class WebNetwork final : public WebSystemObserver {
  public:
    WebNetwork();

    static void report(bool online);
};

} // namespace haylen::platform
