#pragma once

#include <cstdint>

#include "platform/SystemObserver.hpp"
#include "platform/linux/LinuxSignal.hpp"

namespace haylen::platform {

// Follows the memory pressure of the desktop through the memory monitor of GIO 2.64 and later, which the engine loads at run time, and raises a memory warning at each warning of the monitor. Without it no warning arrives.
class LinuxMemory final : public SystemObserver {
  public:
    void observe() override;
    void stop() override;

  private:
    static constexpr std::uint32_t kCriticalMemory = 255;

    static void warned(void* monitor, std::uint32_t level, void* data);

    void* (*getMonitor)() = nullptr;
    LinuxSignal signal;
};

} // namespace haylen::platform
