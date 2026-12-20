#pragma once

#include "platform/SystemObserver.hpp"
#include "platform/linux/LinuxSignal.hpp"

namespace haylen::platform {

// Follows whether the device reaches a network through the network monitor of GIO, which the engine loads at run time. Without it the network stays unknown.
class LinuxNetwork final : public SystemObserver {
  public:
    void observe() override;
    void stop() override;

  private:
    static void changed(void* monitor, int available, void* data);

    void* (*getMonitor)() = nullptr;
    int (*isAvailable)(void* monitor) = nullptr;
    LinuxSignal signal;
};

} // namespace haylen::platform
