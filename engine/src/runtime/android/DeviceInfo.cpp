#include "runtime/android/DeviceInfo.hpp"

#include <cstdint>
#include <string>
#include <vector>

#include "haylen/core/Json.hpp"

namespace haylen::platform::android {

// A watch, a car, a headset and a TV count as what they are whatever the size of their screen.
SystemInfo DeviceInfo::toSystemInfo(std::string_view json) {
    const core::Json device = core::Json::parse(json);
    SystemInfo info;
    info.os = SystemInfo::Os::Android;
    if (device.value("watch", false)) {
        info.deviceKind = SystemInfo::DeviceKind::Watch;
    } else if (device.value("car", false)) {
        info.deviceKind = SystemInfo::DeviceKind::Car;
    } else if (device.value("headset", false)) {
        info.deviceKind = SystemInfo::DeviceKind::Headset;
    } else if (device.value("television", false)) {
        info.deviceKind = SystemInfo::DeviceKind::Tv;
    } else {
        info.deviceKind = device.value("tablet", false) ? SystemInfo::DeviceKind::Tablet : SystemInfo::DeviceKind::Phone;
    }

    info.osVersion = device.value("osVersion", "");
    info.deviceModel = device.value("deviceModel", "");
    info.manufacturer = device.value("manufacturer", "");
    info.cpuName = device.value("cpuName", "");
    info.cpuCores = device.value("cpuCores", 0);
    info.memoryBytes = device.value("memoryBytes", std::uint64_t{0});
    return info;
}

std::vector<std::string> DeviceInfo::toLanguages(std::string_view json) {
    return core::Json::parse(json).get<std::vector<std::string>>();
}

} // namespace haylen::platform::android
