#include "platform/linux/LinuxTimeZone.hpp"

#include <filesystem>
#include <system_error>

#include "platform/BoundaryGuard.hpp"
#include "platform/Process.hpp"
#include "platform/linux/LinuxGlib.hpp"
#include "platform/linux/LinuxSystemReader.hpp"
#include "platform/linux/LinuxTimeZoneReader.hpp"

namespace haylen::platform {

// A new zone replaces the link `/etc/localtime`, which the monitor of the file sees in its folder.
void LinuxTimeZone::observe() {
    report();
    if (!LinuxSystemReader::readVariable("TZ").empty()) {
        return;
    }

    void* library = Process::getCurrent().getCapabilities().get<LinuxGlib>().open();
    if (library == nullptr || !signal.load(library) || !LinuxGlib::find(library, newFileForPath, "g_file_new_for_path") || !LinuxGlib::find(library, monitorFile, "g_file_monitor_file") || !LinuxGlib::find(library, unrefObject, "g_object_unref")) {
        return;
    }

    void* file = newFileForPath(kLocalTime);
    void* monitor = monitorFile(file, 0, nullptr, nullptr);
    unrefObject(file);
    if (monitor != nullptr) {
        signal.connect(monitor, LinuxSignal::Reference::Owned, "changed", reinterpret_cast<LinuxSignal::Callback>(&changed), this);
    }
}

void LinuxTimeZone::stop() {
    signal.disconnect();
}

void LinuxTimeZone::report() {
    std::error_code error;
    Process::getCurrent().getSystemState().reportTimeZone(LinuxTimeZoneReader::read(LinuxSystemReader::readVariable("TZ"), std::filesystem::read_symlink(kLocalTime, error).string()));
}

void LinuxTimeZone::changed(void*, void*, void*, int, void*) {
    BoundaryGuard::run(__func__, [] { report(); });
}

} // namespace haylen::platform
