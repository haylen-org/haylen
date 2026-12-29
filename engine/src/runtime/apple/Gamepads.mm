#import "runtime/apple/Gamepads.hpp"

#import <objc/runtime.h>

#include <algorithm>
#include <ranges>
#include <vector>

#include "haylen/math/Math.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#import "runtime/apple/Remote.hpp"

// The methods of CoreHaptics that a rumble calls, with `id` in place of its types, since the engine reaches the framework through GameController without linking it.
@protocol HaylenHapticEngine <NSObject>

- (BOOL)startAndReturnError:(NSError**)error;
- (id)createPlayerWithPattern:(id)pattern error:(NSError**)error;

@end

@protocol HaylenHapticPattern <NSObject>

- (id)initWithDictionary:(NSDictionary*)pattern error:(NSError**)error;

@end

@protocol HaylenHapticPlayer <NSObject>

- (BOOL)startAtTime:(NSTimeInterval)time error:(NSError**)error;
- (BOOL)stopAtTime:(NSTimeInterval)time error:(NSError**)error;

@end

namespace haylen::platform::apple {

#if !TARGET_OS_TV && !TARGET_OS_OSX
void Gamepads::claim(UIView* view) {
    if (@available(iOS 18.0, visionOS 2.0, *)) {
        GCEventInteraction* interaction = [GCEventInteraction new];
        interaction.handledEventTypes = GCUIEventTypeGamepad;
        [view addInteraction:interaction];
    }
}
#endif

// GameController lists the connected controllers in no lasting order, so every controller stays in the slot it took when it connected. The list of the connected ones keeps its memory from frame to frame.
void Gamepads::poll(std::span<input::GamepadState> states) {
    NSArray<GCController*>* controllers = GCController.controllers;
    connected.clear();
    for (GCController* controller in controllers) {
        if (controller.extendedGamepad != nil || controller.microGamepad != nil) {
            connected.push_back((__bridge const void*)controller);
        }
    }

    slots.update(connected);
    std::erase_if(buttons, [this](const auto& entry) { return std::ranges::find(connected, entry.first) == connected.end(); });

    for (std::size_t index = 0; index < states.size(); ++index) {
        input::GamepadState& state = states[index];
        GCController* controller = find(controllers, slots.getController(index));
        if (controller == nil) {
            state = {};
            continue;
        }

        state.connected = true;
        NSString* vendor = controller.vendorName;
        state.name = vendor != nil ? vendor.UTF8String : "Controller";
        readMotion(controller, state);
        readTouchpads(controller, state);

        std::shared_ptr<GamepadPresses>& followed = buttons[(__bridge const void*)controller];
        if (followed == nullptr) {
            followed = watch(controller);
            followed->setMuted(muted);
        }

        if (controller.extendedGamepad == nil) {
            followed->copyTo(state);
            state.axes = {};
            if (!muted) {
                Remote::read(controller.microGamepad, state);
            }

            continue;
        }

        followed->copyTo(state);
        read(controller.extendedGamepad, state);
        if (muted) {
            state.axes = {};
        }

        state.labels = getLabels(controller.extendedGamepad);
    }
}

#if TARGET_OS_TV
void Gamepads::setMuted(bool value) {
    muted = value;
    for (const std::shared_ptr<GamepadPresses>& followed : buttons | std::views::values) {
        followed->setMuted(value);
    }
}

bool Gamepads::isButtonDown() {
    for (GCController* controller in GCController.controllers) {
        GCExtendedGamepad* pad = controller.extendedGamepad;
        GCMicroGamepad* remote = controller.microGamepad;
        const bool padDown = pad.buttonA.pressed || pad.buttonB.pressed || pad.buttonX.pressed || pad.buttonY.pressed || pad.buttonMenu.pressed || pad.buttonOptions.pressed || pad.dpad.up.pressed || pad.dpad.down.pressed || pad.dpad.left.pressed || pad.dpad.right.pressed;
        if (padDown || remote.buttonA.pressed || remote.buttonX.pressed || remote.buttonMenu.pressed) {
            return true;
        }
    }

    return false;
}
#endif

// The symbol of the bottom face button names the label printed on it.
input::GamepadLabels Gamepads::getLabels(GCExtendedGamepad* pad) {
    NSString* symbol = pad.buttonA.sfSymbolsName;
    if ([symbol hasPrefix:@"a."]) {
        return input::GamepadLabels::Letters;
    }

    if ([symbol hasPrefix:@"b."]) {
        return input::GamepadLabels::SwappedLetters;
    }

    if ([symbol hasPrefix:@"xmark"]) {
        return input::GamepadLabels::Shapes;
    }

    return input::GamepadLabels::Unknown;
}

void Gamepads::rumble(std::size_t slot, float low, float high, float seconds) {
    GCController* controller = find(GCController.controllers, slots.getController(slot));
    Class patternClass = NSClassFromString(@"CHHapticPattern");
    if (controller == nil || controller.haptics == nil || patternClass == nil) {
        return;
    }

    id<HaylenHapticPlayer> previous = objc_getAssociatedObject(controller, &kPlayerKey);
    [previous stopAtTime:0 error:nil];
    objc_setAssociatedObject(controller, &kPlayerKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    const float intensity = std::max(low, high);
    if (intensity <= 0.0F) {
        return;
    }

    id<HaylenHapticEngine> engine = objc_getAssociatedObject(controller, &kEngineKey);
    if (engine == nil) {
        engine = (id<HaylenHapticEngine>)[controller.haptics createEngineWithLocality:GCHapticsLocalityDefault];
        if (engine == nil) {
            return;
        }

        objc_setAssociatedObject(controller, &kEngineKey, engine, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }

    NSDictionary* event = @{
        @"EventType" : @"HapticContinuous",
        @"Time" : @0,
        @"EventDuration" : @(seconds),
        @"EventParameters" : @[ @{@"ParameterID" : @"HapticIntensity",
                                  @"ParameterValue" : @(intensity)},
                                @{@"ParameterID" : @"HapticSharpness",
                                  @"ParameterValue" : @(high / (low + high))} ],
    };
    id<HaylenHapticPattern> pattern = [(id<HaylenHapticPattern>)[patternClass alloc] initWithDictionary:@{@"Pattern" : @[ @{@"Event" : event} ]} error:nil];
    if (pattern == nil || ![engine startAndReturnError:nil]) {
        return;
    }

    id<HaylenHapticPlayer> player = [engine createPlayerWithPattern:pattern error:nil];
    if ([player startAtTime:0 error:nil]) {
        objc_setAssociatedObject(controller, &kPlayerKey, player, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
}

void Gamepads::setMotion(input::GamepadMotion::Sensors sensors) {
    motion = sensors;
}

// GameController measures the pull of gravity in units of gravity on the axes of the controller, while the engine reads the push that holds it up in meters per second squared. A controller whose sensors wait for the app runs them only while the app asks, and the Siri Remote runs its own.
void Gamepads::readMotion(GCController* controller, input::GamepadState& state) const {
    state.motionSensors.reset();
    state.motion = {};
    GCMotion* sensors = controller.motion;
    if (sensors == nil) {
        return;
    }

    state.motionSensors.set(static_cast<std::size_t>(input::MotionSensor::Accelerometer));
    state.motionSensors.set(static_cast<std::size_t>(input::MotionSensor::Gyroscope), sensors.hasRotationRate);
    state.motionSensors.set(static_cast<std::size_t>(input::MotionSensor::Attitude), sensors.hasAttitude);
    const bool wanted = motion.any();
    if (sensors.sensorsRequireManualActivation && sensors.sensorsActive != wanted) {
        sensors.sensorsActive = wanted;
    }

    if (!wanted || (sensors.sensorsRequireManualActivation && !sensors.sensorsActive)) {
        return;
    }

    const auto take = [this, &state](input::MotionSensor sensor) { return state.motionSensors.test(static_cast<std::size_t>(sensor)) && motion.test(static_cast<std::size_t>(sensor)); };
    if (take(input::MotionSensor::Accelerometer)) {
        const GCAcceleration value = sensors.acceleration;
        state.motion.acceleration = {static_cast<float>(-value.x) * math::Math::kStandardGravity, static_cast<float>(-value.y) * math::Math::kStandardGravity, static_cast<float>(-value.z) * math::Math::kStandardGravity};
        state.motion.sensors.set(static_cast<std::size_t>(input::MotionSensor::Accelerometer));
    }

    if (take(input::MotionSensor::Gyroscope)) {
        const GCRotationRate value = sensors.rotationRate;
        state.motion.rotationRate = {static_cast<float>(value.x), static_cast<float>(value.y), static_cast<float>(value.z)};
        state.motion.sensors.set(static_cast<std::size_t>(input::MotionSensor::Gyroscope));
    }

    if (take(input::MotionSensor::Attitude)) {
        const GCQuaternion value = sensors.attitude;
        state.motion.attitude = {static_cast<float>(value.x), static_cast<float>(value.y), static_cast<float>(value.z), static_cast<float>(value.w)};
        state.motion.sensors.set(static_cast<std::size_t>(input::MotionSensor::Attitude));
    }
}

// The touchpads of the profile of a controller tell whether a finger touches them, and their surface runs from -1 to 1 with up positive, while the engine reads them from 0 to 1 from the top left corner. The touchpad of the Siri Remote is its stick instead.
void Gamepads::readTouchpads(GCController* controller, input::GamepadState& state) {
    state.touchpad = {};

    if (controller.extendedGamepad == nil) {
        return;
    }

    // The profile keeps its touchpads by name in no lasting order, so the names in order give every touchpad its slot.
    NSDictionary<NSString*, GCControllerTouchpad*>* touchpads = controller.physicalInputProfile.touchpads;
    std::size_t slot = 0;
    for (NSString* name in [touchpads.allKeys sortedArrayUsingSelector:@selector(compare:)]) {
        if (slot == state.touchpad.size()) {
            return;
        }

        GCControllerTouchpad* touchpad = touchpads[name];
        input::TouchpadFinger& finger = state.touchpad[slot];
        finger.touchpad = static_cast<std::uint8_t>(slot++);
        finger.down = touchpad.touchState != GCTouchStateUp;
        finger.position = {(touchpad.touchSurface.xAxis.value + 1.0F) / 2.0F, (1.0F - touchpad.touchSurface.yAxis.value) / 2.0F};
        finger.pressure = finger.down ? 1.0F : 0.0F;
    }
}

GCController* Gamepads::find(NSArray<GCController*>* controllers, const void* identity) {
    for (GCController* controller in controllers) {
        if ((__bridge const void*)controller == identity) {
            return controller;
        }
    }

    return nil;
}

std::shared_ptr<GamepadPresses> Gamepads::watch(GCController* controller) {
    auto followed = std::make_shared<GamepadPresses>();
    GCExtendedGamepad* pad = controller.extendedGamepad;
    if (pad == nil) {
        Remote::watch(controller.microGamepad, followed);
        return followed;
    }

    follow(pad.buttonA, input::GamepadButton::South, followed);
    follow(pad.buttonB, input::GamepadButton::East, followed);
    follow(pad.buttonX, input::GamepadButton::West, followed);
    follow(pad.buttonY, input::GamepadButton::North, followed);
    follow(pad.leftShoulder, input::GamepadButton::LeftShoulder, followed);
    follow(pad.rightShoulder, input::GamepadButton::RightShoulder, followed);
    follow(pad.buttonOptions, input::GamepadButton::Back, followed);
    follow(pad.buttonMenu, input::GamepadButton::Start, followed);
    follow(pad.buttonHome, input::GamepadButton::Guide, followed);
    follow(pad.leftThumbstickButton, input::GamepadButton::LeftStick, followed);
    follow(pad.rightThumbstickButton, input::GamepadButton::RightStick, followed);

    follow(pad.dpad.up, input::GamepadButton::DpadUp, followed);
    follow(pad.dpad.down, input::GamepadButton::DpadDown, followed);
    follow(pad.dpad.left, input::GamepadButton::DpadLeft, followed);
    follow(pad.dpad.right, input::GamepadButton::DpadRight, followed);
    return followed;
}

void Gamepads::follow(GCControllerButtonInput* element, input::GamepadButton button, const std::shared_ptr<GamepadPresses>& buttons) {
    buttons->set(button, element.pressed);

    const std::shared_ptr<GamepadPresses> followed = buttons;
    element.pressedChangedHandler = ^(GCControllerButtonInput*, float, BOOL pressed) { BoundaryGuard::run("a button of the gamepad", [&] { followed->set(button, pressed); }); };
}

void Gamepads::read(GCExtendedGamepad* pad, input::GamepadState& state) {
    // GameController reports up as positive, while the engine follows the screen with down as positive.
    state.axes[static_cast<std::size_t>(input::GamepadAxis::LeftX)] = pad.leftThumbstick.xAxis.value;
    state.axes[static_cast<std::size_t>(input::GamepadAxis::LeftY)] = -pad.leftThumbstick.yAxis.value;
    state.axes[static_cast<std::size_t>(input::GamepadAxis::RightX)] = pad.rightThumbstick.xAxis.value;
    state.axes[static_cast<std::size_t>(input::GamepadAxis::RightY)] = -pad.rightThumbstick.yAxis.value;
    state.axes[static_cast<std::size_t>(input::GamepadAxis::LeftTrigger)] = pad.leftTrigger.value;
    state.axes[static_cast<std::size_t>(input::GamepadAxis::RightTrigger)] = pad.rightTrigger.value;
}

} // namespace haylen::platform::apple
