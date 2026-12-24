#include "runtime/linux/Memory.hpp"

#include "haylen/platform/BoundaryGuard.hpp"
#include "haylen/platform/Event.hpp"
#include "platform/SystemStateService.hpp"
#include "runtime/Process.hpp"
#include "runtime/linux/Glib.hpp"

namespace haylen::platform::linux {

void Memory::observe() {
    void* library = Process::getCurrent().getCapabilities().get<Glib>().open();
    if (library == nullptr || !signal.load(library) || !Glib::find(library, getMonitor, "g_memory_monitor_dup_default")) {
        return;
    }

    signal.connect(getMonitor(), Signal::Reference::Owned, "low-memory-warning", reinterpret_cast<Signal::Callback>(&warned), this);
}

void Memory::stop() {
    signal.disconnect();
}

// GIO warns at a low, a medium and a critical level, and only the last one says that the system is about to end processes.
void Memory::warned(void*, std::uint32_t level, void*) {
    BoundaryGuard::run(__func__, [&] { Process::getCurrent().getSystemState().reportMemoryWarning(level >= kCriticalMemory ? Event::MemoryLevel::Critical : Event::MemoryLevel::Warning); });
}

} // namespace haylen::platform::linux
