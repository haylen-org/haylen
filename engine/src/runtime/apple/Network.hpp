#pragma once

#import <Network/Network.h>

#include "runtime/SystemObserver.hpp"

namespace haylen::platform::apple {

// Follows the network path of the device with `NWPathMonitor` and reports whether it reaches the network, first when the monitor starts and then on every change.
class Network final : public SystemObserver {
  public:
    void observe() override;
    void stop() override;

  private:
    nw_path_monitor_t monitor = nil;
};

} // namespace haylen::platform::apple
