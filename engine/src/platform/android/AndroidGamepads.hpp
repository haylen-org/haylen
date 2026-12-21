#pragma once

#include <game-activity/GameActivity.h>

#include <cstdint>
#include <memory>
#include <mutex>
#include <span>
#include <string>

#include "haylen/input/GamepadButton.hpp"
#include "haylen/input/GamepadState.hpp"
#include "platform/android/AndroidGamepadStates.hpp"
#include "platform/android/AndroidJni.hpp"

namespace haylen::platform {

// Controllers read from the input events of GameActivity, which the frame thread receives while it polls them, and whose vibrators `dev.haylen.HaylenGamepads` runs.
class AndroidGamepads final {
  public:
    explicit AndroidGamepads(std::shared_ptr<AndroidJni> value);

    // GameActivity copies only the position axes of motion events unless others are enabled, while controllers report sticks, triggers and hats on theirs.
    static void enableAxes();

    // Answers on the UI thread whether a key is a button of a controller, which the app takes from the views and the system.
    [[nodiscard]] static bool takesKey(const GameActivityKeyEvent& event);

    // Take a key or a motion event before the other readers of input and return whether it came from a controller. They run on the frame thread.
    [[nodiscard]] bool handleKey(const GameActivityKeyEvent& event);
    [[nodiscard]] bool handleMotion(const GameActivityMotionEvent& event);

    void poll(std::span<input::GamepadState> states);

    // Gives a controller that Android adds its slot, its name and the labels of the vendor id of its maker, and frees the slot of one that Android removes.
    void add(std::int32_t device, std::string name, std::uint16_t vendor);
    void remove(std::int32_t device);

    // Centers the sticks and the triggers of every controller when the window of the app loses the focus, on the frame thread in order with the input events.
    void releaseAxes();

    // Runs the vibrators of the controller in a slot, which Android gives controllers that have them.
    void rumble(std::size_t slot, float low, float high, float seconds);

  private:
    std::shared_ptr<AndroidJni> jni;
    AndroidJni::Method rumbleMethod;
    std::mutex mutex;
    AndroidGamepadStates controllers;

    [[nodiscard]] static bool isController(std::int32_t source) noexcept;
    void readMotion(const GameActivityMotionEvent& event);
    [[nodiscard]] static bool toButton(std::int32_t code, input::GamepadButton& button);
};

} // namespace haylen::platform
