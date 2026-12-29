#pragma once

#include <thread>

#include "haylen/platform/SystemInfo.hpp"
#include "haylen/platform/SystemProvider.hpp"
#include "platform/SystemService.hpp"

namespace haylen::platform::headless {

// The system of the headless runtime, which reports the state that its device keeps, a desktop of the operating system the run happens on until a test tells another device, and which the apps that start afterwards read.
class System final : public SystemProvider {
  public:
    // What the system reports: the device, whether a pointer device is connected and whether held keys repeat.
    struct State {
        SystemInfo info = System::describeMachine();
        bool pointerDevice = true;
        bool edgeBack = false;
        bool keyRepeats = true;
    };

    explicit System(const State& value) noexcept : state(value) {}

    [[nodiscard]] std::string_view getName() noexcept override {
        return "headless";
    }

    [[nodiscard]] SystemClient::Info getInfo() override {
        return SystemService::toContract(state.info);
    }

    [[nodiscard]] bool hasPointerDevice() noexcept override {
        return state.pointerDevice;
    }

    [[nodiscard]] bool hasKeyRepeats() noexcept override {
        return state.keyRepeats;
    }

    [[nodiscard]] bool hasEdgeBack() noexcept override {
        return state.edgeBack;
    }

    // A desktop of the operating system that the run happens on, with the cores of the machine.
    [[nodiscard]] static SystemInfo describeMachine() {
        SystemInfo info;
#if defined(__APPLE__)
        info.os = SystemInfo::Os::MacOs;
#elif defined(_WIN32)
        info.os = SystemInfo::Os::Windows;
#else
        info.os = SystemInfo::Os::Linux;
#endif
        info.deviceKind = SystemInfo::DeviceKind::Desktop;
        info.cpuCores = static_cast<int>(std::thread::hardware_concurrency());
        return info;
    }

  private:
    const State& state;
};

} // namespace haylen::platform::headless
