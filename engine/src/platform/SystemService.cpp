#include "platform/SystemService.hpp"

#include <string>
#include <utility>

namespace haylen::platform {

SystemService::SystemService(std::string_view name, ReadInfo readInfo, Answer pointerDevice, Answer keyRepeats, Answer edgeBack) : platformName(name), readDevice(std::move(readInfo)), answerPointerDevice(std::move(pointerDevice)), answerKeyRepeats(std::move(keyRepeats)), answerEdgeBack(std::move(edgeBack)) {}

std::string_view SystemService::getName() noexcept {
    return platformName;
}

SystemClient::Info SystemService::getInfo() {
    std::call_once(read, [this] { info = readDevice(); });
    return toContract(info);
}

bool SystemService::hasPointerDevice() noexcept {
    return answerPointerDevice();
}

bool SystemService::hasKeyRepeats() noexcept {
    return answerKeyRepeats();
}

bool SystemService::hasEdgeBack() noexcept {
    return answerEdgeBack();
}

SystemClient::Info SystemService::toContract(const SystemInfo& value) noexcept {
    using Os = SystemClient::Os;
    using DeviceKind = SystemClient::DeviceKind;
    Os os = Os::Port;
    switch (value.os) {
    case SystemInfo::Os::MacOs:
        os = Os::MacOs;
        break;
    case SystemInfo::Os::Windows:
        os = Os::Windows;
        break;
    case SystemInfo::Os::Linux:
        os = Os::Linux;
        break;
    case SystemInfo::Os::Ios:
        os = Os::Ios;
        break;
    case SystemInfo::Os::IpadOs:
        os = Os::IpadOs;
        break;
    case SystemInfo::Os::TvOs:
        os = Os::TvOs;
        break;
    case SystemInfo::Os::VisionOs:
        os = Os::VisionOs;
        break;
    case SystemInfo::Os::Android:
        os = Os::Android;
        break;
    case SystemInfo::Os::Web:
        os = Os::Web;
        break;
    case SystemInfo::Os::Port:
        break;
    }

    DeviceKind kind = DeviceKind::Desktop;
    switch (value.deviceKind) {
    case SystemInfo::DeviceKind::Desktop:
        break;
    case SystemInfo::DeviceKind::Phone:
        kind = DeviceKind::Phone;
        break;
    case SystemInfo::DeviceKind::Tablet:
        kind = DeviceKind::Tablet;
        break;
    case SystemInfo::DeviceKind::Tv:
        kind = DeviceKind::Tv;
        break;
    case SystemInfo::DeviceKind::Watch:
        kind = DeviceKind::Watch;
        break;
    case SystemInfo::DeviceKind::Car:
        kind = DeviceKind::Car;
        break;
    case SystemInfo::DeviceKind::Headset:
        kind = DeviceKind::Headset;
        break;
    case SystemInfo::DeviceKind::Browser:
        kind = DeviceKind::Browser;
        break;
    }

    return {.os = os, .osVersion = value.osVersion, .deviceModel = value.deviceModel, .manufacturer = value.manufacturer, .deviceKind = kind, .cpuName = value.cpuName, .cpuCores = static_cast<std::uint32_t>(value.cpuCores), .memoryBytes = value.memoryBytes, .scrollFriction = value.scrollFriction, .touchSlop = value.touchSlop, .minimumFlingSpeed = value.minimumFlingSpeed, .maximumFlingSpeed = value.maximumFlingSpeed, .touchTarget = value.touchTarget};
}

SystemInfo SystemService::fromContract(const SystemClient::Info& value) {
    using Os = SystemClient::Os;
    using DeviceKind = SystemClient::DeviceKind;
    SystemInfo result{.osVersion = std::string(value.osVersion), .deviceModel = std::string(value.deviceModel), .manufacturer = std::string(value.manufacturer), .cpuName = std::string(value.cpuName), .cpuCores = static_cast<int>(value.cpuCores), .memoryBytes = value.memoryBytes, .scrollFriction = value.scrollFriction, .touchSlop = value.touchSlop, .minimumFlingSpeed = value.minimumFlingSpeed, .maximumFlingSpeed = value.maximumFlingSpeed, .touchTarget = value.touchTarget};
    switch (value.os) {
    case Os::MacOs:
        result.os = SystemInfo::Os::MacOs;
        break;
    case Os::Windows:
        result.os = SystemInfo::Os::Windows;
        break;
    case Os::Linux:
        result.os = SystemInfo::Os::Linux;
        break;
    case Os::Ios:
        result.os = SystemInfo::Os::Ios;
        break;
    case Os::IpadOs:
        result.os = SystemInfo::Os::IpadOs;
        break;
    case Os::TvOs:
        result.os = SystemInfo::Os::TvOs;
        break;
    case Os::VisionOs:
        result.os = SystemInfo::Os::VisionOs;
        break;
    case Os::Android:
        result.os = SystemInfo::Os::Android;
        break;
    case Os::Web:
        result.os = SystemInfo::Os::Web;
        break;
    case Os::Port:
        result.os = SystemInfo::Os::Port;
        break;
    }

    switch (value.deviceKind) {
    case DeviceKind::Desktop:
        result.deviceKind = SystemInfo::DeviceKind::Desktop;
        break;
    case DeviceKind::Phone:
        result.deviceKind = SystemInfo::DeviceKind::Phone;
        break;
    case DeviceKind::Tablet:
        result.deviceKind = SystemInfo::DeviceKind::Tablet;
        break;
    case DeviceKind::Tv:
        result.deviceKind = SystemInfo::DeviceKind::Tv;
        break;
    case DeviceKind::Watch:
        result.deviceKind = SystemInfo::DeviceKind::Watch;
        break;
    case DeviceKind::Car:
        result.deviceKind = SystemInfo::DeviceKind::Car;
        break;
    case DeviceKind::Headset:
        result.deviceKind = SystemInfo::DeviceKind::Headset;
        break;
    case DeviceKind::Browser:
        result.deviceKind = SystemInfo::DeviceKind::Browser;
        break;
    }

    return result;
}

} // namespace haylen::platform
