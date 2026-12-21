#pragma once

#include <cstdint>

#include "runtime/SystemObserver.hpp"
#include "runtime/linux/Signal.hpp"

namespace haylen::platform::linux {

// Follows the memory pressure of the desktop through the memory monitor of GIO 2.64 and later, which the engine loads at run time, and raises a memory warning at each warning of the monitor. Without it no warning arrives.
class Memory final : public SystemObserver {
  public:
    void observe() override;
    void stop() override;

  private:
    static constexpr std::uint32_t kCriticalMemory = 255;

    static void warned(void* monitor, std::uint32_t level, void* data);

    void* (*getMonitor)() = nullptr;
    Signal signal;
};

} // namespace haylen::platform::linux
