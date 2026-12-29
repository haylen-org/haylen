#pragma once

#include <TargetConditionals.h>

#import <GameController/GameController.h>
#if !TARGET_OS_TV && !TARGET_OS_OSX
#import <UIKit/UIKit.h>
#endif

#include <array>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "haylen/input/GamepadMotion.hpp"
#include "haylen/input/GamepadState.hpp"
#include "haylen/platform/Rumble.hpp"
#include "runtime/GamepadPresses.hpp"
#include "runtime/GamepadSlots.hpp"
#include "runtime/GamepadTriggers.hpp"

namespace haylen::platform::apple {

// Controllers read through GameController, each one in the slot it took when it connected. The Siri Remote of the Apple TV counts as a controller too, with the motion of its sensors.
class Gamepads final {
  public:
    // Hears from the start which controllers connect and disconnect, and reads their list only after one did.
    Gamepads();
    Gamepads(const Gamepads&) = delete;
    Gamepads& operator=(const Gamepads&) = delete;
    ~Gamepads();

    void poll(std::span<input::GamepadState> states);

    // Plays a continuous haptic event on the controller in the slot through the haptics engine of the controller, whose intensity follows the stronger motor and whose sharpness follows the share of the high frequency motor, or stops it.
    void rumble(std::size_t slot, const Rumble& rumble);

    // Runs the motion sensors of the controllers that have them while the set holds any, which also reaches the controllers that connect later.
    void setMotion(input::GamepadMotion::Sensors sensors);

    // Asks the system to leave its own gestures of the buttons, such as the screenshot of a long press of Options, or to run them before the app hears the button, which it does by default. The Menu button of the Apple TV always keeps them, since it leaves the app from its root screen.
    void setSystemGestures(bool value);

#if TARGET_OS_TV
    // Keeps every button and stick from the app while the keyboard of the system types with them.
    void setMuted(bool value);

    // Whether GameController holds a button of a controller down. The touch surface of the remote is no button, since a finger rests on it.
    [[nodiscard]] bool isButtonDown();
#endif

#if !TARGET_OS_TV && !TARGET_OS_OSX
    // Hands the buttons of every controller to GameController alone while the view or one of its subviews is the first responder, so UIKit turns none of them into a press, such as B into the Menu press that the app would hear as escape. It adds the `GCEventInteraction` of gamepads to the view from iOS, iPadOS and Mac Catalyst 18 and visionOS 2, the systems that have it.
    static void claim(UIView* view);
#endif

  private:
    // What the handlers of a controller write, which hold it too.
    struct Held {
        GamepadPresses buttons;
        GamepadTriggers triggers;
    };

    struct Controller {
        GCController* device = nil;
        std::shared_ptr<Held> held;
        std::string name;
        GamepadLabels labels = GamepadLabels::Unknown;
    };

    // Takes the controllers that connected, lets go of those that disconnected and reads the labels again, which the person changes in the settings of the system.
    void refresh();
    [[nodiscard]] Controller* find(const void* identity);
    static void readSticks(GCExtendedGamepad* pad, input::GamepadState& state);

    // Begins to follow the buttons and the triggers of a controller that connected.
    [[nodiscard]] static std::shared_ptr<Held> watch(GCController* controller);
    void applySystemGestures(GCController* controller) const;

    // Takes each change of a button as the system reports it. A gamepad without the button has no element for it, whose messages do nothing.
    static void follow(GCControllerButtonInput* element, input::GamepadButton button, const std::shared_ptr<Held>& held);
    static void follow(GCControllerButtonInput* element, GamepadTriggers::Side side, const std::shared_ptr<Held>& held);
    void readMotion(GCController* controller, input::GamepadState& state) const;
    static void readTouchpads(GCController* controller, input::GamepadState& state);
    [[nodiscard]] static GamepadLabels getLabels(GCExtendedGamepad* pad);

    std::vector<Controller> controllers;
    std::vector<const void*> connected;
    GamepadSlots slots;
    NSArray<id<NSObject>>* observers = nil;
    input::GamepadMotion::Sensors motion;
    bool changed = true;
    bool muted = false;
    bool systemGestures = true;

    // The keys of the objects that a controller keeps for its rumble: its haptics engine and the player of the last rumble.
    static constexpr char kEngineKey = 0;
    static constexpr char kPlayerKey = 0;
};

} // namespace haylen::platform::apple
