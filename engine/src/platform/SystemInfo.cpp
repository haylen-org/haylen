#include "haylen/platform/SystemInfo.hpp"

#include <algorithm>

namespace haylen::platform {

core::Json SystemInfo::toJson() const {
    core::Json json{{"os", osName(os)}, {"deviceKind", deviceKindName(deviceKind)}, {"architecture", architectureName(architecture)}, {"bits", bits}};
    const std::array<std::pair<const char*, const std::string*>, 5> texts{{{"osVersion", &osVersion}, {"deviceModel", &deviceModel}, {"manufacturer", &manufacturer}, {"cpuName", &cpuName}, {"gpuName", &gpuName}}};
    for (const auto& [key, text] : texts) {
        if (!text->empty()) {
            json[key] = *text;
        }
    }

    if (cpuCores > 0) {
        json["cpuCores"] = cpuCores;
    }

    if (memoryBytes > 0) {
        json["memoryBytes"] = memoryBytes;
    }

    return json;
}

std::string_view SystemInfo::osName(Os value) noexcept {
    return core::EnumNames<Os>::name(value);
}

std::string_view SystemInfo::architectureName(Architecture value) noexcept {
    return core::EnumNames<Architecture>::name(value);
}

std::string_view SystemInfo::deviceKindName(DeviceKind value) noexcept {
    return core::EnumNames<DeviceKind>::name(value);
}

} // namespace haylen::platform
