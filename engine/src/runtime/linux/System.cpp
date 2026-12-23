#include "runtime/linux/System.hpp"

#include <sys/utsname.h>
#include <unistd.h>

#include <cstdint>
#include <cstdlib>

#include "runtime/linux/SystemReader.hpp"

namespace haylen::platform::linux {

SystemInfo System::getInfo() {
    const long pages = sysconf(_SC_PHYS_PAGES);
    const long pageSize = sysconf(_SC_PAGESIZE);
    return {
        .os = SystemInfo::Os::Linux,
        .osVersion = getSystemVersion(),
        .deviceModel = SystemReader::readValue("/sys/class/dmi/id/product_name"),
        .manufacturer = SystemReader::readValue("/sys/class/dmi/id/sys_vendor"),
        .deviceKind = SystemInfo::DeviceKind::Desktop,
        .cpuName = SystemReader::readCpuName(SystemReader::readText("/proc/cpuinfo")),
        .cpuCores = static_cast<int>(sysconf(_SC_NPROCESSORS_ONLN)),
        .memoryBytes = pages > 0 && pageSize > 0 ? static_cast<std::uint64_t>(pages) * static_cast<std::uint64_t>(pageSize) : 0,
    };
}

std::string System::readVariable(const char* name) {
    const char* value = std::getenv(name);
    return value != nullptr ? value : "";
}

// The distribution names itself in `os-release`, which `/usr/lib` holds where `/etc` has none, and every distribution shares the release of the kernel.
std::string System::getSystemVersion() {
    std::string osRelease = SystemReader::readText("/etc/os-release");
    if (osRelease.empty()) {
        osRelease = SystemReader::readText("/usr/lib/os-release");
    }

    utsname kernel{};
    return SystemReader::readOsVersion(osRelease, uname(&kernel) == 0 ? kernel.release : "");
}

} // namespace haylen::platform::linux
