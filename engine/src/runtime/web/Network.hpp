#pragma once

#include "runtime/web/SystemObserver.hpp"

namespace haylen::platform::web {

// Follows whether the browser reaches a network, through `navigator.onLine` and the `online` and `offline` events of the page.
class Network final : public SystemObserver {
  public:
    Network();

    static void report(bool online);
};

} // namespace haylen::platform::web
