#pragma once

#include "runtime/web/SystemObserver.hpp"

namespace haylen::platform::web {

// Follows the battery through the Battery Status API, which the page reads before the runtime starts. A browser without it reports nothing, so the battery stays unknown.
class Battery final : public SystemObserver {
  public:
    Battery();

    // A full battery on mains power does not charge, as on the other platforms.
    static void report(double level, bool charging, bool full);
};

} // namespace haylen::platform::web
