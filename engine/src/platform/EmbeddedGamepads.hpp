#pragma once

#include <array>
#include <cstddef>
#include <memory>

#include "haylen/contract/HaylenContract.h"
#include "haylen/input/Input.hpp"
#include "haylen/input/VirtualGamepadProvider.hpp"
#include "haylen/input/VirtualGamepadsClient.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::platform {

// The gamepads of the app around an embedded app, which the embedded app reads as virtual gamepads of its own. A gamepad that connects to the app around it connects to the embedded app too, with its buttons and axes while the embedded app has the input of the player and at rest otherwise, and the rumbles of the embedded app reach the gamepad only meanwhile.
class EmbeddedGamepads final {
  public:
    // Follows the gamepads of the app around it into the virtual gamepads of the embedded app, once a frame before the frame of the embedded app, under the owner of what the runtime adds to the embedded app.
    void update(core::Engine& host, input::VirtualGamepadsClient gamepads, HaylenOwner owner, bool forwarded);

    // Forgets every gamepad as the engine of the embedded app closes, whose virtual gamepads end with it.
    void clear() noexcept;

  private:
    // A gamepad of the app around the embedded app as the embedded app sees it.
    class Pad final : public input::VirtualGamepadProvider {
      public:
        Pad(core::Engine& owner, std::size_t gamepad) noexcept : host(owner), slot(gamepad) {}

        void rumble(float low, float high, float seconds) override;

        HaylenHandle handle = 0;
        bool forwarded = false;

      private:
        core::Engine& host;
        std::size_t slot;
    };

    std::array<std::unique_ptr<Pad>, input::Input::kMaxGamepads> pads;
    std::array<bool, input::Controls::kGamepadButtonCount> restButtons{};
    std::array<float, input::Controls::kGamepadAxisCount> restAxes{};
};

} // namespace haylen::platform
