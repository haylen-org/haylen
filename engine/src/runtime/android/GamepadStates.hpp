#pragma once

#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "haylen/input/GamepadButton.hpp"
#include "haylen/input/GamepadState.hpp"
#include "haylen/input/Input.hpp"
#include "runtime/GamepadPresses.hpp"
#include "runtime/GamepadTriggers.hpp"
#include "runtime/android/GamepadMapping.hpp"
#include "runtime/android/GamepadMappings.hpp"

namespace haylen::platform::android {

// The controllers that the input events of Android report, each in the gamepad slot that its device takes with its first event and keeps until Android removes the device. It compiles on every platform, so the tests of every host check it.
class GamepadStates final {
  public:
    // The sticks and the triggers of one motion event, and the hat that many controllers report the directional pad with.
    struct Motion {
        float leftX = 0.0F;
        float leftY = 0.0F;
        float rightX = 0.0F;
        float rightY = 0.0F;
        float leftTrigger = 0.0F;
        float rightTrigger = 0.0F;
        float hatX = 0.0F;
        float hatY = 0.0F;
    };

    // A controller that finds every slot taken changes nothing until a slot frees up.
    void press(std::int32_t device, input::GamepadButton button, bool down);
    void move(std::int32_t device, const Motion& motion);

    // The key of the left or the right trigger, which a controller with analog triggers also sends as they pass a point of their way, while the axis alone counts there. A trigger that is a plain button is pressed all the way or not at all.
    void pressTrigger(std::int32_t device, bool right, bool down);

    // Centers the sticks, the triggers and the hat of every controller, whose next motion event brings their position back. Android sends motion events only to the window with the focus, so a stick released while another window has it would keep its last value otherwise, while the releases of buttons still arrive.
    void releaseAxes();

    // What Android tells of a controller that it adds.
    struct Controller {
        std::string name;
        GamepadLabels labels = GamepadLabels::Unknown;
        std::uint16_t vendor = 0;
        std::uint16_t product = 0;

        // Whether the triggers report how far they are pressed. The ones of other controllers, such as those of a Nintendo Switch, are plain buttons.
        bool analogTriggers = true;

        // Where the controls of a controller lie that reports them in other places than the names of Android say, with its axes in the order of the mapping.
        std::optional<GamepadMapping> mapping{};
        std::vector<GamepadMappings::Axis> axes{};
    };

    // Connects a controller that Android added, with its name, the labels of its face buttons and its USB ids, before its first event, and frees the slot of one that Android removed.
    void add(std::int32_t device, Controller controller);
    void remove(std::int32_t device);

    // The axes that a mapped controller reports, or nothing for every other one, whose events `press`, `pressTrigger` and `move` take.
    [[nodiscard]] const std::vector<GamepadMappings::Axis>* findMappedAxes(std::int32_t device) const noexcept;

    // Take a key of a mapped controller by its number in `GamepadMapping`, and its axes as Android reports them, in the order of `findMappedAxes`, with the hat.
    void pressMapped(std::int32_t device, std::size_t key, bool down);
    void moveMapped(std::int32_t device, std::span<const float> values, float hatX, float hatY);

    // Keeps a device out of the slots until Android removes it, such as the fingerprint reader of a phone, whose events call themselves those of a controller.
    void refuse(std::int32_t device);
    [[nodiscard]] bool isRefused(std::int32_t device) const noexcept;

    // Writes every slot for this frame, with the presses and the pulls of the triggers that ended since the last one.
    void copyTo(std::span<input::GamepadState> states);

    // The device of Android in a gamepad slot, or none.
    [[nodiscard]] std::optional<std::int32_t> getDevice(std::size_t slot) const noexcept;

  private:
    // The buttons of the directional pad in the order of the bits of a hat: left, right, up and down.
    static constexpr std::array<input::GamepadButton, 4> kDirections{input::GamepadButton::DpadLeft, input::GamepadButton::DpadRight, input::GamepadButton::DpadUp, input::GamepadButton::DpadDown};

    // What a mapped controller reported last.
    struct Mapped {
        GamepadMapping mapping;
        std::vector<GamepadMappings::Axis> axes;
        GamepadMapping::Report report;
        std::bitset<4> hat;
    };

    void apply(std::size_t slot, const Motion& motion);
    void applyMapped(std::size_t slot);
    [[nodiscard]] static std::bitset<4> readHat(float x, float y) noexcept;

    // Presses the directions that either the keys of the directional pad or the hat hold.
    void holdDirections(std::size_t slot);

    // Returns the slot of the controller, which takes the first free slot with its first event, or nothing while every slot is taken.
    [[nodiscard]] std::optional<std::size_t> claim(std::int32_t device);

    std::array<std::optional<std::int32_t>, input::Input::kMaxGamepads> devices{};
    std::vector<std::int32_t> refused;
    std::array<input::GamepadState, input::Input::kMaxGamepads> gamepads{};
    std::array<GamepadPresses, input::Input::kMaxGamepads> buttons{};

    // The directions that the keys of the directional pad hold and those that the hat holds.
    std::array<std::bitset<4>, input::Input::kMaxGamepads> pads{};
    std::array<std::bitset<4>, input::Input::kMaxGamepads> hats{};

    std::array<std::optional<Mapped>, input::Input::kMaxGamepads> mapped{};

    // The triggers, and the controllers whose triggers are keys alone.
    std::array<GamepadTriggers, input::Input::kMaxGamepads> triggers{};
    std::bitset<input::Input::kMaxGamepads> digitalTriggers{};
};

} // namespace haylen::platform::android
