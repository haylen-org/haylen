#include "platform/EmbeddedGamepads.hpp"

#include <algorithm>
#include <functional>

#include "haylen/core/Engine.hpp"
#include "haylen/input/GamepadButton.hpp"
#include "haylen/input/GamepadState.hpp"
#include "haylen/input/Gamepads.hpp"

namespace haylen::platform {

void EmbeddedGamepads::follow(core::Engine& host, bool forwarded) {
    const input::Input& devices = host.getService<input::Input>();
    for (std::size_t slot = 0; slot < states.size(); ++slot) {
        const input::GamepadState& device = devices.getGamepad(slot);
        EmbeddedRecording::Gamepad& state = states[slot];
        state.slot = slot;
        state.connected = device.connected;
        if (!device.connected) {
            continue;
        }

        state.name = device.name;
        state.labels = device.labels;
        state.buttons = forwarded ? device.buttons : decltype(state.buttons){};
        state.axes = forwarded ? device.axes : decltype(state.axes){};
        for (std::size_t button = 0; button < state.pressed.size(); ++button) {
            state.pressed[button] = forwarded && devices.isGamepadPressed(slot, static_cast<input::GamepadButton>(button));
        }
    }
}

void EmbeddedGamepads::play(std::span<const EmbeddedRecording::Gamepad> changes) {
    for (const EmbeddedRecording::Gamepad& change : changes) {
        states[change.slot] = change;
    }
}

void EmbeddedGamepads::reset() noexcept {
    for (EmbeddedRecording::Gamepad& state : states) {
        state.connected = false;
    }
}

// A gamepad that leaves the app around it leaves the embedded app, and one that arrives joins it with the name and the labels that the app around it reads.
void EmbeddedGamepads::write(core::Engine& host, input::VirtualGamepadsClient gamepads, HaylenOwner owner, bool forwarded) {
    if (!gamepads.isPresent()) {
        return;
    }

    for (std::size_t slot = 0; slot < pads.size(); ++slot) {
        const EmbeddedRecording::Gamepad& state = states[slot];
        std::unique_ptr<Pad>& pad = pads[slot];
        if (!state.connected) {
            if (pad) {
                gamepads.remove(pad->handle);
                pad.reset();
            }

            continue;
        }

        if (!pad) {
            pad = std::make_unique<Pad>(host, slot);
            pad->handle = gamepads.add(pad->getClient(), {.name = state.name, .labels = state.labels}, owner);
        }

        pad->forwarded = forwarded;
        writePresses(gamepads, pad->handle, state);
        gamepads.write(pad->handle, {.buttons = state.buttons, .axes = state.axes});
    }
}

// Every button that went down in the frame goes up and down once before the state of the frame, so the embedded app hears a tap that is over and a button that was pressed again.
void EmbeddedGamepads::writePresses(input::VirtualGamepadsClient gamepads, HaylenHandle handle, const EmbeddedRecording::Gamepad& state) {
    if (std::ranges::none_of(state.pressed, std::identity{})) {
        return;
    }

    auto buttons = state.buttons;
    for (const bool down : {false, true}) {
        for (std::size_t button = 0; button < buttons.size(); ++button) {
            buttons[button] = state.pressed[button] ? down : state.buttons[button];
        }

        gamepads.write(handle, {.buttons = buttons, .axes = state.axes});
    }
}

void EmbeddedGamepads::clear() noexcept {
    for (std::unique_ptr<Pad>& pad : pads) {
        pad.reset();
    }
}

// A rumble of the embedded app while it lacks the input of the player would shake a gamepad that the app around it plays with, so it reaches nothing.
void EmbeddedGamepads::Pad::rumble(float low, float high, float seconds) {
    if (forwarded) {
        host.getService<input::Gamepads>().rumble(slot, low, high, seconds);
    }
}

} // namespace haylen::platform
