#pragma once

#include <cstdint>
#include <optional>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Owners.hpp"
#include "haylen/input/Gamepads.hpp"
#include "haylen/input/VirtualGamepadClient.hpp"
#include "haylen/input/VirtualGamepadsClient.hpp"
#include "haylen/input/VirtualGamepadsProvider.hpp"

namespace haylen::input {

// The provider of `haylen.input.VirtualGamepads`, which adds the virtual gamepads of plugins to the gamepads of the app and hands each one the rumbles that the app sends it.
class VirtualGamepadsService final : public input::VirtualGamepadsProvider {
  public:
    explicit VirtualGamepadsService(input::Gamepads& target) noexcept : gamepads(target) {}

    // Takes the owners of the kernel once the engine starts the plugin.
    void start(const core::Owners& value) noexcept {
        owners = value;
    }

    HaylenHandle add(input::VirtualGamepadClient gamepad, const input::VirtualGamepadsClient::Description& description, HaylenOwner owner) override;
    void remove(HaylenHandle gamepad) override;
    void write(HaylenHandle gamepad, const input::VirtualGamepadsClient::State& state) override;
    [[nodiscard]] std::uint32_t getGamepad(HaylenHandle gamepad) override;

  private:
    [[nodiscard]] static bool isKnown(platform::GamepadLabels labels) noexcept;
    [[nodiscard]] static input::Gamepads::State readState(HaylenHandle gamepad, const input::VirtualGamepadsClient::State& state);
    void requireAdded(HaylenHandle gamepad) const;

    input::Gamepads& gamepads;
    std::optional<core::Owners> owners;
};

} // namespace haylen::input
