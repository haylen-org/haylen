#pragma once

#include "runtime/SystemObserver.hpp"
#include "runtime/linux/Signal.hpp"

namespace haylen::platform::linux {

// Follows whether the device reaches a network through the network monitor of GIO, which the engine loads at run time. Without it the network stays unknown.
class Network final : public SystemObserver {
  public:
    void observe() override;
    void stop() override;

  private:
    static void changed(void* monitor, int available, void* data);

    void* (*getMonitor)() = nullptr;
    int (*isAvailable)(void* monitor) = nullptr;
    Signal signal;
};

} // namespace haylen::platform::linux
