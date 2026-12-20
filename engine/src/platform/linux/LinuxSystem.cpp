#include "platform/linux/LinuxSystem.hpp"

#include <sys/utsname.h>
#include <unistd.h>

#include <cstdint>

#include "platform/linux/LinuxSystemReader.hpp"

namespace haylen::platform {

SystemInfo LinuxSystem::getInfo() {
    const long pages = sysconf(_SC_PHYS_PAGES);
    const long pageSize = sysconf(_SC_PAGESIZE);
    return {
        .os = SystemInfo::Os::Linux,
        .osVersion = getSystemVersion(),
        .deviceModel = LinuxSystemReader::readValue("/sys/class/dmi/id/product_name"),
        .manufacturer = LinuxSystemReader::readValue("/sys/class/dmi/id/sys_vendor"),
        .deviceKind = SystemInfo::DeviceKind::Desktop,
        .cpuName = LinuxSystemReader::readCpuName(LinuxSystemReader::readText("/proc/cpuinfo")),
        .cpuCores = static_cast<int>(sysconf(_SC_NPROCESSORS_ONLN)),
        .memoryBytes = pages > 0 && pageSize > 0 ? static_cast<std::uint64_t>(pages) * static_cast<std::uint64_t>(pageSize) : 0,
    };
}

// The distribution names itself in `os-release`, which `/usr/lib` holds where `/etc` has none, and every distribution shares the release of the kernel.
std::string LinuxSystem::getSystemVersion() {
    std::string osRelease = LinuxSystemReader::readText("/etc/os-release");
    if (osRelease.empty()) {
        osRelease = LinuxSystemReader::readText("/usr/lib/os-release");
    }

    utsname kernel{};
    return LinuxSystemReader::readOsVersion(osRelease, uname(&kernel) == 0 ? kernel.release : "");
}

} // namespace haylen::platform
