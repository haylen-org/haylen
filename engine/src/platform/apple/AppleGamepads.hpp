#pragma once

#include <TargetConditionals.h>

#import <GameController/GameController.h>
#if !TARGET_OS_TV && !TARGET_OS_OSX
#import <UIKit/UIKit.h>
#endif

#include <span>
#include <vector>

#include "haylen/input/GamepadMotion.hpp"
#include "haylen/input/GamepadState.hpp"
#include "platform/GamepadSlots.hpp"

namespace haylen::platform {

// Controllers read through GameController, each one in the slot it took when it connected. The Siri Remote of the Apple TV counts as a controller too, with the motion of its sensors.
class AppleGamepads final {
  public:
    static void poll(std::span<input::GamepadState> states);

    // Plays a continuous haptic event on the controller in the slot through the haptics engine of the controller, whose intensity follows the stronger motor and whose sharpness follows the share of the high frequency motor, or stops it.
    static void rumble(std::size_t slot, float low, float high, float seconds);

    // Runs the motion sensors of the controllers that have them while the set holds any, which also reaches the controllers that connect later.
    static void setMotion(input::GamepadMotion::Sensors sensors);

#if !TARGET_OS_TV && !TARGET_OS_OSX
    // Hands the buttons of every controller to GameController alone while the view or one of its subviews is the first responder, so UIKit turns none of them into a press, such as B into the Menu press that the app would hear as escape. It adds the `GCEventInteraction` of gamepads to the view from iOS, iPadOS and Mac Catalyst 18 and visionOS 2, the systems that have it.
    static void claim(UIView* view);
#endif

  private:
    static GamepadSlots slots;
    static std::vector<const void*> connected;
    static input::GamepadMotion::Sensors motion;

    [[nodiscard]] static GCController* find(NSArray<GCController*>* controllers, const void* identity);
    static void read(GCExtendedGamepad* pad, input::GamepadState& state);
    static void readMotion(GCController* controller, input::GamepadState& state);
    static void readTouchpads(GCController* controller, input::GamepadState& state);
    [[nodiscard]] static input::GamepadLabels getLabels(GCExtendedGamepad* pad);

    // The keys of the objects that a controller keeps for its rumble: its haptics engine and the player of the last rumble.
    static char engineKey;
    static char playerKey;
};

} // namespace haylen::platform
