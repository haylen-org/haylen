#pragma once

#include "platform/SystemObserver.hpp"
#include "platform/linux/LinuxSignal.hpp"

namespace haylen::platform {

// Follows the power saver of the desktop through the power profile monitor of GIO 2.70 and later, which the engine loads at run time. Without it the power saving mode stays unknown.
class LinuxPowerSaving final : public SystemObserver {
  public:
    void observe() override;
    void stop() override;

  private:
    void report(void* monitor);
    static void changed(void* monitor, void* property, void* data);

    void* (*getMonitor)() = nullptr;
    int (*isEnabled)(void* monitor) = nullptr;
    LinuxSignal signal;
};

} // namespace haylen::platform
