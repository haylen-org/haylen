#pragma once

#include <game-activity/GameActivity.h>

#include <cstdint>
#include <memory>
#include <mutex>
#include <span>
#include <string>

#include "haylen/input/GamepadButton.hpp"
#include "haylen/input/GamepadState.hpp"
#include "haylen/platform/Rumble.hpp"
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

    // Gives a controller that Android adds its slot, its name, its USB ids, the labels of the vendor id of its maker and what its triggers report, and frees the slot of one that Android removes.
    void add(std::int32_t device, std::string name, std::uint16_t vendor, std::uint16_t product, bool analogTriggers);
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

    [[nodiscard]] bool isController(std::int32_t device, std::int32_t source);
    void readMotion(const GameActivityMotionEvent& event);
    [[nodiscard]] static bool isTrigger(std::int32_t code) noexcept;
    [[nodiscard]] static bool toButton(std::int32_t code, input::GamepadButton& button);
};

} // namespace haylen::platform::android
