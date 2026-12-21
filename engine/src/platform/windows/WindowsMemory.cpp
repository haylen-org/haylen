#include "platform/windows/WindowsMemory.hpp"

#include <utility>

#include "haylen/platform/Event.hpp"
#include "platform/BoundaryGuard.hpp"
#include "platform/Process.hpp"
#include "platform/SystemStateService.hpp"

namespace haylen::platform {

void WindowsMemory::observe() {
    low = CreateMemoryResourceNotification(LowMemoryResourceNotification);
    high = CreateMemoryResourceNotification(HighMemoryResourceNotification);
    if (low == nullptr || high == nullptr) {
        return;
    }

    observing = true;
    waitFor(low, &lowReached);
}

// The last wait ends before the observer goes, and `UnregisterWaitEx` with `INVALID_HANDLE_VALUE` returns once a callback that runs finished, so no callback reaches an observer that stopped.
void WindowsMemory::stop() {
    HANDLE ended = nullptr;
    {
        const std::scoped_lock lock(mutex);
        observing = false;
        ended = std::exchange(wait, nullptr);
    }

    if (ended != nullptr) {
        UnregisterWaitEx(ended, INVALID_HANDLE_VALUE);
    }

    for (HANDLE* notification : {&low, &high}) {
        if (*notification != nullptr) {
            CloseHandle(*notification);
            *notification = nullptr;
        }
    }
}

void CALLBACK WindowsMemory::lowReached(void* context, BOOLEAN) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        auto& memory = *static_cast<WindowsMemory*>(context);
        Process::getCurrent().getSystemState().reportMemoryWarning(Event::MemoryLevel::Warning);
        memory.waitFor(memory.high, &recovered);
    });
    // clang-format on
}

void CALLBACK WindowsMemory::recovered(void* context, BOOLEAN) {
    // clang-format off
    BoundaryGuard::run(__func__, [&] {
        auto& memory = *static_cast<WindowsMemory*>(context);
        memory.waitFor(memory.low, &lowReached);
    });
    // clang-format on
}

// A wait that runs once still needs its handle released, which its own callback may do while it runs. The lock keeps a callback from releasing the wait before the registration that started it has stored its handle, and from starting a wait once the observer stopped.
void WindowsMemory::waitFor(HANDLE notification, WAITORTIMERCALLBACK callback) {
    const std::scoped_lock lock(mutex);
    if (!observing) {
        return;
    }

    if (wait != nullptr) {
        UnregisterWait(wait);
    }

    if (!RegisterWaitForSingleObject(&wait, notification, callback, this, INFINITE, WT_EXECUTEONLYONCE)) {
        wait = nullptr;
    }
}

} // namespace haylen::platform
