#pragma once

#include <game-activity/GameActivity.h>

#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "haylen/input/GamepadButton.hpp"
#include "haylen/input/GamepadState.hpp"
#include "haylen/platform/Rumble.hpp"
#include "runtime/android/GamepadMappings.hpp"
#include "runtime/android/GamepadStates.hpp"
#include "runtime/android/Jni.hpp"

namespace haylen::platform::android {

// Controllers read from the input events of GameActivity, which the frame thread receives while it polls them, and whose vibrators `dev.haylen.HaylenGamepads` runs.
class Gamepads final {
  public:
    explicit Gamepads(std::shared_ptr<Jni> value);

    // GameActivity copies only the position axes of motion events unless others are enabled, while controllers report sticks, triggers and hats on theirs.
    static void enableAxes();

    // Answers whether a key is a button of a controller, which the app takes from the views and the system, from any thread.
    [[nodiscard]] bool takesKey(const GameActivityKeyEvent& event);

    // Take a key or a motion event before the other readers of input and return whether it came from a controller. They run on the frame thread.
    [[nodiscard]] bool handleKey(const GameActivityKeyEvent& event);
    [[nodiscard]] bool handleMotion(const GameActivityMotionEvent& event);

    void poll(std::span<input::GamepadState> states);

    // Gives a controller that Android adds its slot, its name, its USB ids, the labels of the vendor id of its maker, what its triggers report and its mapping when the list of controllers knows it, and frees the slot of one that Android removes.
    // Puts together what Android tells of a controller, whose axes come as three numbers each: the axis, its lowest and its highest value.
    [[nodiscard]] static GamepadMappings::Identity describe(std::int32_t vendor, std::int32_t product, std::int32_t keys, std::span<const float> axes);
    void add(std::int32_t device, std::string name, GamepadMappings::Identity identity, bool analogTriggers);
    void remove(std::int32_t device);

    // Leaves the events of a device that Android only lists as a controller to the other readers of input.
    void refuse(std::int32_t device);

    // Centers the sticks and the triggers of every controller when the window of the app loses the focus, on the frame thread in order with the input events.
    void releaseAxes();

    // Runs the vibrators of the controller in a slot, which Android gives controllers that have them.
    void rumble(std::size_t slot, const Rumble& rumble);

  private:
    std::shared_ptr<Jni> jni;
    Jni::Method rumbleMethod;
    std::mutex mutex;
    GamepadStates controllers;
    GamepadMappings mappings;
    std::vector<float> values;

    [[nodiscard]] bool isController(std::int32_t device, std::int32_t source);
    void readMotion(const GameActivityMotionEvent& event);
    [[nodiscard]] static bool isTrigger(std::int32_t code) noexcept;
    // The number of a key in `GamepadMapping`, where the back and the menu key of a controller are its back and its start button.
    [[nodiscard]] static std::optional<std::size_t> toMappedKey(std::int32_t code) noexcept;
    [[nodiscard]] static bool toButton(std::int32_t code, input::GamepadButton& button);
};

} // namespace haylen::platform::android
