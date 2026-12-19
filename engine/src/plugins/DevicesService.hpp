#pragma once

#include <map>
#include <mutex>
#include <optional>
#include <span>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Lifetime.hpp"
#include "haylen/input/DeviceClient.hpp"
#include "haylen/input/DeviceState.hpp"
#include "haylen/input/DevicesClient.hpp"
#include "haylen/input/DevicesProvider.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::input {
class Input;
}

namespace haylen::plugins {

// The provider of `haylen.input.Devices`, which hands the devices that plugins add, and the values that their plugins write from any thread, to the input of the player in every stage `haylen.stage.input`. A device leaves the input once it is removed or its owner ends.
class DevicesService final : public input::DevicesProvider {
  public:
    explicit DevicesService(input::Input& target) noexcept : input(target) {}

    // Takes the owners of the kernel once the engine starts the plugin.
    void start(const core::LifetimesService& owners) noexcept {
        lifetimes = &owners;
    }

    // Brings the devices that came, that left and the values that their plugins wrote into the input, which the input plugin does in the stage `haylen.stage.input`.
    void update();

    [[nodiscard]] HaylenHandle add(input::DeviceClient device, const input::DevicesClient::Description& description, HaylenOwner owner) override;
    void remove(HaylenHandle device) override;
    void write(HaylenHandle device, std::span<const HaylenInputDevicesValue> values) override;
    void rumble(HaylenHandle device, float low, float high, float seconds) override;

  private:
    // A device that a plugin added, whose state waits for the next stage `haylen.stage.input` to reach the input.
    struct Entry {
        input::DeviceClient client;
        core::Lifetime owner;
        std::optional<input::DeviceState> arriving;
    };

    [[nodiscard]] static input::DeviceState describe(HaylenHandle id, const input::DevicesClient::Description& description);
    [[nodiscard]] static bool isKnown(input::ControlKind kind) noexcept;
    [[nodiscard]] Entry& require(HaylenHandle device);

    input::Input& input;
    const core::LifetimesService* lifetimes = nullptr;
    std::map<HaylenHandle, Entry> devices;
    std::vector<HaylenHandle> leaving;
    HaylenHandle next = 1;

    // The values that the plugins wrote since the last stage, one for each control of each device, which the threads of the plugins write and the frame thread reads.
    std::mutex mutex;
    std::map<HaylenHandle, std::vector<math::Vec4>> written;
};

} // namespace haylen::plugins
