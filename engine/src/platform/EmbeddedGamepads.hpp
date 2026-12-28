#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/input/Input.hpp"
#include "haylen/input/VirtualGamepadProvider.hpp"
#include "haylen/input/VirtualGamepadsClient.hpp"
#include "haylen/platform/EmbeddedRecording.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::platform {

// The gamepads of the app around an embedded app, which the embedded app reads as virtual gamepads of its own. A gamepad that connects to the app around it connects to the embedded app too, with its buttons and axes while the embedded app has the input of the player and at rest otherwise, and the rumbles of the embedded app reach the gamepad only meanwhile. While the embedded app plays a recording, its gamepads are those of the recording.
class EmbeddedGamepads final {
  public:
    // Reads the gamepads of the app around it, at rest while the embedded app lacks the input of the player.
    void follow(core::Engine& host, bool forwarded);

    // Takes the gamepads that changed in a frame of a recording, each over the state it had.
    void play(std::span<const EmbeddedRecording::Gamepad> changes);

    // Disconnects every gamepad, as a recording starts, whose first frame connects those that the app had.
    void reset() noexcept;

    // Writes the gamepads into the virtual gamepads of the embedded app, once a frame before the frame of the embedded app, under the owner of what the runtime adds to the embedded app, whose rumbles reach the app around it while it has the input of the player.
    void write(core::Engine& host, input::VirtualGamepadsClient gamepads, HaylenOwner owner, bool forwarded);

    // The gamepads as the embedded app reads them, one for each slot of the app around it.
    [[nodiscard]] std::span<const EmbeddedRecording::Gamepad> getStates() const noexcept {
        return states;
    }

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

    static void writePresses(input::VirtualGamepadsClient gamepads, HaylenHandle handle, const EmbeddedRecording::Gamepad& state);

    std::array<std::unique_ptr<Pad>, input::Input::kMaxGamepads> pads;
    std::array<EmbeddedRecording::Gamepad, input::Input::kMaxGamepads> states{};
};

} // namespace haylen::platform
