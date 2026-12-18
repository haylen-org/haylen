#pragma once

#include <thread>
#include <utility>

#include "haylen/platform/SystemInfo.hpp"
#include "haylen/platform/SystemProvider.hpp"
#include "platform/SystemService.hpp"

namespace haylen::platform {

// The system of the headless runtime, which reports a desktop of the operating system the tests run on until a test tells another device, and which the apps that start afterwards read.
class HeadlessSystem final : public SystemProvider {
  public:
    HeadlessSystem() {
#if defined(__APPLE__)
        info.os = SystemInfo::Os::MacOs;
#elif defined(_WIN32)
        info.os = SystemInfo::Os::Windows;
#else
        info.os = SystemInfo::Os::Linux;
#endif
        info.deviceKind = SystemInfo::DeviceKind::Desktop;
        info.cpuCores = static_cast<int>(std::thread::hardware_concurrency());
    }

    [[nodiscard]] std::string_view getName() noexcept override {
        return "headless";
    }

    [[nodiscard]] SystemClient::Info getInfo() override {
        return SystemService::toContract(info);
    }

    [[nodiscard]] bool hasPointerDevice() noexcept override {
        return pointerDevice;
    }

    [[nodiscard]] bool hasKeyRepeats() noexcept override {
        return keyRepeats;
    }

    void setInfo(SystemInfo value) {
        info = std::move(value);
    }

    void setPointerDevice(bool value) noexcept {
        pointerDevice = value;
    }

    void setKeyRepeats(bool value) noexcept {
        keyRepeats = value;
    }

  private:
    SystemInfo info;
    bool pointerDevice = true;
    bool keyRepeats = true;
};

} // namespace haylen::platform
