#include "runtime/linux/TimeZone.hpp"

#include <filesystem>
#include <system_error>

#include "platform/BoundaryGuard.hpp"
#include "runtime/Process.hpp"
#include "runtime/linux/Glib.hpp"
#include "runtime/linux/SystemReader.hpp"
#include "runtime/linux/TimeZoneReader.hpp"

namespace haylen::platform::linux {

// A new zone replaces the link `/etc/localtime`, which the monitor of the file sees in its folder.
void TimeZone::observe() {
    report();
    if (!SystemReader::readVariable("TZ").empty()) {
        return;
    }

    void* library = Process::getCurrent().getCapabilities().get<Glib>().open();
    if (library == nullptr || !signal.load(library) || !Glib::find(library, newFileForPath, "g_file_new_for_path") || !Glib::find(library, monitorFile, "g_file_monitor_file") || !Glib::find(library, unrefObject, "g_object_unref")) {
        return;
    }

    void* file = newFileForPath(kLocalTime);
    void* monitor = monitorFile(file, 0, nullptr, nullptr);
    unrefObject(file);
    if (monitor != nullptr) {
        signal.connect(monitor, Signal::Reference::Owned, "changed", reinterpret_cast<Signal::Callback>(&changed), this);
    }
}

void TimeZone::stop() {
    signal.disconnect();
}

void TimeZone::report() {
    std::error_code error;
    Process::getCurrent().getSystemState().reportTimeZone(TimeZoneReader::read(SystemReader::readVariable("TZ"), std::filesystem::read_symlink(kLocalTime, error).string()));
}

void TimeZone::changed(void*, void*, void*, int, void*) {
    BoundaryGuard::run(__func__, [] { report(); });
}

} // namespace haylen::platform::linux
