#pragma once

#include <array>
#include <span>

#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/input/Controls.hpp"
#include "haylen/input/GamepadLabels.hpp"
#include "haylen/input/GamepadMotion.hpp"
#include "haylen/input/GamepadState.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/platform/GamepadsClient.hpp"

namespace haylen::platform {

// Converts the gamepads of a platform between the states of the engine and the slots of `haylen.platform.Gamepads`, whose labels keep the order of the labels of the engine.
class ContractGamepads final {
  public:
    using Sensors = std::array<bool, input::Controls::kMotionSensorCount>;

    // The slots in the form of the contract, which borrow the names, buttons and axes of the states until the next write, so a frame writes them without allocating.
    class Pads final {
      public:
        [[nodiscard]] GamepadsClient::Pads write(std::span<const input::GamepadState> states) noexcept;

      private:
        struct Slot {
            Sensors sensors{};
            Sensors readings{};
            std::array<HaylenPlatformGamepadsFinger, input::Controls::kTouchpadFingerCount> fingers{};
        };

        std::array<Slot, input::Input::kMaxGamepads> slots{};
        std::array<HaylenPlatformGamepadsPad, input::Input::kMaxGamepads> pads{};
    };

    // Reads the slots into the states, and empties every state past the slots.
    static void read(const GamepadsClient::Pads& pads, std::span<input::GamepadState> states);

    [[nodiscard]] static Sensors write(const input::GamepadMotion::Sensors& value) noexcept;
    [[nodiscard]] static input::GamepadMotion::Sensors read(std::span<const bool> value) noexcept;

    [[nodiscard]] static GamepadsClient::Labels write(input::GamepadLabels value) noexcept;
    [[nodiscard]] static input::GamepadLabels read(GamepadsClient::Labels value) noexcept;
};

} // namespace haylen::platform
