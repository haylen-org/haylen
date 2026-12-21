#include "platform/linux/LinuxMemory.hpp"

#include "haylen/platform/Event.hpp"
#include "platform/BoundaryGuard.hpp"
#include "platform/Process.hpp"
#include "platform/SystemStateService.hpp"
#include "platform/linux/LinuxGlib.hpp"

namespace haylen::platform {

void LinuxMemory::observe() {
    void* library = Process::getCurrent().getCapabilities().get<LinuxGlib>().open();
    if (library == nullptr || !signal.load(library) || !LinuxGlib::find(library, getMonitor, "g_memory_monitor_dup_default")) {
        return;
    }

    signal.connect(getMonitor(), LinuxSignal::Reference::Owned, "low-memory-warning", reinterpret_cast<LinuxSignal::Callback>(&warned), this);
}

void LinuxMemory::stop() {
    signal.disconnect();
}

// GIO warns at a low, a medium and a critical level, and only the last one says that the system is about to end processes.
void LinuxMemory::warned(void*, std::uint32_t level, void*) {
    BoundaryGuard::run(__func__, [&] { Process::getCurrent().getSystemState().reportMemoryWarning(level >= kCriticalMemory ? Event::MemoryLevel::Critical : Event::MemoryLevel::Warning); });
}

} // namespace haylen::platform
