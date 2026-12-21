#pragma once

#include <windows.h>

#include <mutex>

#include "runtime/SystemObserver.hpp"

namespace haylen::platform::windows {

// Follows the memory resource notifications of Windows, which signal when the available physical memory falls below the low threshold of the system and when it rises above the high one. Each fall raises one memory warning, and the next warning waits until the memory recovered, on the thread pool of the system. Windows tells no critical level.
class Memory final : public SystemObserver {
  public:
    void observe() override;
    void stop() override;

  private:
    static void CALLBACK lowReached(void* context, BOOLEAN timedOut);
    static void CALLBACK recovered(void* context, BOOLEAN timedOut);
    void waitFor(HANDLE notification, WAITORTIMERCALLBACK callback);

    std::mutex mutex;
    HANDLE low = nullptr;
    HANDLE high = nullptr;
    HANDLE wait = nullptr;
    bool observing = false;
};

} // namespace haylen::platform::windows
