#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <span>

#include "haylen/input/GamepadMotion.hpp"
#include "haylen/input/GamepadState.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/platform/GamepadsProvider.hpp"
#include "platform/ContractGamepads.hpp"

namespace haylen::platform {

// Provides `haylen.platform.Gamepads` for a platform of the engine from the functions that read its gamepads, run their motion sensors and rumble them.
class GamepadsService final : public GamepadsProvider {
  public:
    struct Functions {
        std::function<void(std::span<input::GamepadState> states)> poll;
        std::function<void(input::GamepadMotion::Sensors sensors)> motion;
        std::function<void(std::size_t slot, float low, float high, float seconds)> rumble;
    };

    explicit GamepadsService(Functions value);

    [[nodiscard]] GamepadsClient::Pads poll() noexcept override;
    void setMotion(std::span<const bool> sensors) noexcept override;
    void rumble(std::uint32_t slot, float low, float high, float seconds) noexcept override;

  private:
    Functions functions;
    std::array<input::GamepadState, input::Input::kMaxGamepads> states{};
    ContractGamepads::Pads pads;
};

} // namespace haylen::platform
