#pragma once

#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/FailureList.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/input/Controls.hpp"
#include "haylen/input/GamepadState.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/platform/GamepadLabels.hpp"
#include "haylen/platform/GamepadsClient.hpp"

namespace haylen::input {

// The gamepads of an app: those of `haylen.platform.Gamepads` and the virtual gamepads that plugins and the app add, such as the controller of a remote control over the network or of a tutorial that plays by itself, which the app reads as any gamepad of `input::Input`. A gamepad of the platform takes the gamepad of the app of its slot, and a virtual gamepad, or a gamepad of the platform whose slot another one holds, takes the first gamepad that no other one holds. Each keeps its gamepad while it stays connected, a gamepad that leaves frees its place only for the next update, so the app hears it leave first, and the rumbles of the app reach the gamepad in that place. The built-in plugin `haylen.input` provides it, and every method runs on the frame thread but `write`.
class Gamepads final {
  public:
    static constexpr std::string_view kService = "haylen.input.Gamepads";

    // A virtual gamepad: its name and labels, which the app reads as those of a gamepad, and what runs the rumbles that the app sends it, which may be empty.
    struct Virtual {
        std::string name;
        platform::GamepadLabels labels = platform::GamepadLabels::Unknown;
        std::function<void(float low, float high, float seconds)> rumble;
    };

    // The buttons and axes of a virtual gamepad, with the sticks from -1 to 1 and the triggers from 0 to 1.
    struct State {
        std::array<bool, Controls::kGamepadButtonCount> buttons{};
        std::array<float, Controls::kGamepadAxisCount> axes{};
    };

    // Reads the gamepads of the platform from the service, which may be absent on a platform without gamepads.
    void setPlatform(platform::GamepadsClient value) noexcept {
        platform = value;
    }

    // Adds a virtual gamepad, which ends with its owner, with every button up and every axis at 0. It takes a gamepad of the app in the next `update`, and its identifiers never repeat.
    std::uint64_t add(Virtual gamepad, core::Lifetime owner);

    // Removes a virtual gamepad, which the app reads as a gamepad that left in the next `update`. Throws `std::out_of_range` for a gamepad that was removed or whose owner ended.
    void remove(std::uint64_t id);

    // Writes the buttons and axes of a virtual gamepad from any thread, which the app reads from the next `update` on, and every button that went down between two writes counts as a press, also when a later write lets it go before the update. Returns `false` for a gamepad that was removed, and throws `std::invalid_argument` for an axis outside its range.
    bool write(std::uint64_t id, const State& state);

    // Returns whether a virtual gamepad is added and neither removed nor ended with its owner.
    [[nodiscard]] bool contains(std::uint64_t id) const noexcept;

    // Returns the gamepad of the app that a virtual gamepad is, from 0, or none until the next `update` and while every gamepad is taken. Throws `std::out_of_range` for a gamepad that was removed or whose owner ended.
    [[nodiscard]] std::optional<std::size_t> findGamepad(std::uint64_t id) const;

    // Runs the low and the high frequency motors of a gamepad of the app, each from 0 to 1, for the seconds, where the gamepad rumbles. Throws `std::invalid_argument` for a gamepad outside `Input::kMaxGamepads`, an intensity outside 0 to 1 or seconds that are not positive.
    void rumble(std::size_t index, float low, float high, float seconds);

    // Stops every gamepad that rumbles, which the input plugin does when the window loses the focus, the app leaves the foreground or the app stops. A gamepad that fails to stop keeps no other one rumbling, and `takeFailures` hands over every failure.
    void stopRumbles() noexcept;
    [[nodiscard]] std::vector<std::exception_ptr> takeFailures() noexcept;

    // Removes every virtual gamepad and lets go of every gamepad of the app at once, which the input plugin does as the app stops, after it stopped their rumbles, so the functions of the rumbles go before the runtime of the scripts that made them.
    void clear();

    // Reads the gamepads of the platform and the virtual gamepads into the gamepads of the app once for the frame.
    void update(std::span<GamepadState, Input::kMaxGamepads> states);

  private:
    // What the writers of a virtual gamepad wrote, with how many times each button went down since it was added.
    struct Written {
        State state{};
        std::array<std::uint32_t, Controls::kGamepadButtonCount> presses{};
    };

    struct Entry {
        Virtual gamepad;
        core::Lifetime owner;
        Written written{};
    };

    // Who holds a gamepad of the app: a slot of the platform, a virtual gamepad or nobody.
    struct Holder {
        std::optional<std::size_t> platformSlot;
        std::uint64_t entry = 0;

        [[nodiscard]] bool isFree() const noexcept {
            return !platformSlot && entry == 0;
        }
    };

    static void requireState(const State& state);
    [[nodiscard]] const Entry* find(std::uint64_t id) const noexcept;
    [[nodiscard]] const Entry& require(std::uint64_t id) const;
    [[nodiscard]] bool isHeld(const Holder& holder) const noexcept;
    void place(const Holder& holder, std::optional<std::size_t> preferred, const std::bitset<Input::kMaxGamepads>& freed) noexcept;
    void releaseGone(std::bitset<Input::kMaxGamepads>& freed) noexcept;
    void rumbleHolder(std::size_t index, float low, float high, float seconds);
    void dropEnded();

    platform::GamepadsClient platform;
    std::array<GamepadState, Input::kMaxGamepads> platformStates{};
    std::array<Holder, Input::kMaxGamepads> holders{};
    std::map<std::uint64_t, Entry> entries;
    std::uint64_t next = 1;
    std::bitset<Input::kMaxGamepads> rumbling;
    core::FailureList failures;

    // What the writers wrote until now, which any thread writes and the frame thread reads.
    mutable std::mutex mutex;
    std::map<std::uint64_t, Written> written;
};

} // namespace haylen::input
