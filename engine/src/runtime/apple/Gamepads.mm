#import "runtime/apple/Gamepads.hpp"

#import <objc/runtime.h>

#include <algorithm>
#include <utility>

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

Gamepads::Gamepads() {
    NSMutableArray<id<NSObject>>* added = [NSMutableArray array];
    for (NSNotificationName name in @[ GCControllerDidConnectNotification, GCControllerDidDisconnectNotification, GCControllerUserCustomizationsDidChangeNotification ]) {
        [added addObject:[NSNotificationCenter.defaultCenter addObserverForName:name object:nil queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification*) { changed = true; }]];
    }

    observers = added;
}

Gamepads::~Gamepads() {
    for (id<NSObject> observer in observers) {
        [NSNotificationCenter.defaultCenter removeObserver:observer];
    }
}

#if !TARGET_OS_TV && !TARGET_OS_OSX
void Gamepads::claim(UIView* view) {
    if (@available(iOS 18.0, visionOS 2.0, *)) {
        GCEventInteraction* interaction = [GCEventInteraction new];
        interaction.handledEventTypes = GCUIEventTypeGamepad;
        [view addInteraction:interaction];
    }
}
#endif

void Gamepads::refresh() {
    if (!std::exchange(changed, false)) {
        return;
    }

    NSArray<GCController*>* present = GCController.controllers;
    std::erase_if(controllers, [present](const Controller& controller) { return ![present containsObject:controller.device]; });
    for (GCController* device in present) {
        if ((device.extendedGamepad == nil && device.microGamepad == nil) || find((__bridge const void*)device) != nullptr) {
            continue;
        }

        NSString* vendor = device.vendorName;
        Controller& controller = controllers.emplace_back(Controller{.device = device, .held = watch(device), .name = vendor != nil ? vendor.UTF8String : "Controller"});
        controller.held->buttons.setMuted(muted);
        applySystemGestures(device);
    }

    connected.clear();
    for (Controller& controller : controllers) {
        controller.labels = getLabels(controller.device.extendedGamepad);
        connected.push_back((__bridge const void*)controller.device);
    }
}

// Every controller stays in the slot it took when it connected.
void Gamepads::poll(std::span<input::GamepadState> states) {
    refresh();
    slots.update(connected);

    for (std::size_t index = 0; index < states.size(); ++index) {
        input::GamepadState& state = states[index];
        Controller* controller = find(slots.getController(index));
        if (controller == nullptr) {
            state = {};
            continue;
        }

        state.connected = true;
        state.name = controller->name;
        state.labels = controller->labels;
        readMotion(controller->device, state);
        readTouchpads(controller->device, state);
        controller->held->buttons.copyTo(state);
        state.axes = {};
        controller->held->triggers.take(state);

        if (controller->device.extendedGamepad == nil) {
            Remote::read(controller->device.microGamepad, state);
        } else {
            readSticks(controller->device.extendedGamepad, state);
        }

        if (muted) {
            state.axes = {};
        }
    }
}

// A controller that connects after this takes the state too.
void Gamepads::setSystemGestures(bool value) {
    systemGestures = value;
    for (const Controller& controller : controllers) {
        applySystemGestures(controller.device);
    }
}

void Gamepads::applySystemGestures(GCController* controller) const {
    if (controller.extendedGamepad == nil) {
        return;
    }

    for (GCControllerButtonInput* button in controller.physicalInputProfile.buttons.allValues) {
#if TARGET_OS_TV
        if (button == controller.extendedGamepad.buttonMenu) {
            continue;
        }
#endif

        if (button.boundToSystemGesture) {
            button.preferredSystemGestureState = systemGestures ? GCSystemGestureStateEnabled : GCSystemGestureStateDisabled;
        }
    }
}

#if TARGET_OS_TV
void Gamepads::setMuted(bool value) {
    muted = value;
    for (const Controller& controller : controllers) {
        controller.held->buttons.setMuted(value);
    }
}

bool Gamepads::isButtonDown() {
    refresh();
    for (const Controller& controller : controllers) {
        GCExtendedGamepad* pad = controller.device.extendedGamepad;
        GCMicroGamepad* remote = controller.device.microGamepad;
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
    Controller* found = find(slots.getController(slot));
    GCController* controller = found != nullptr ? found->device : nil;
    Class patternClass = NSClassFromString(@"CHHapticPattern");
    if (controller.haptics == nil || patternClass == nil) {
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

Gamepads::Controller* Gamepads::find(const void* identity) {
    const auto found = std::ranges::find_if(controllers, [identity](const Controller& controller) { return (__bridge const void*)controller.device == identity; });
    return found != controllers.end() ? &*found : nullptr;
}

std::shared_ptr<Gamepads::Held> Gamepads::watch(GCController* controller) {
    auto held = std::make_shared<Held>();
    GCExtendedGamepad* pad = controller.extendedGamepad;
    if (pad == nil) {
        Remote::watch(controller.microGamepad, std::shared_ptr<GamepadPresses>(held, &held->buttons));
        return held;
    }

    follow(pad.buttonA, input::GamepadButton::South, held);
    follow(pad.buttonB, input::GamepadButton::East, held);
    follow(pad.buttonX, input::GamepadButton::West, held);
    follow(pad.buttonY, input::GamepadButton::North, held);
    follow(pad.leftShoulder, input::GamepadButton::LeftShoulder, held);
    follow(pad.rightShoulder, input::GamepadButton::RightShoulder, held);
    follow(pad.buttonOptions, input::GamepadButton::Back, held);
    follow(pad.buttonMenu, input::GamepadButton::Start, held);
    follow(pad.buttonHome, input::GamepadButton::Guide, held);
    follow(pad.leftThumbstickButton, input::GamepadButton::LeftStick, held);
    follow(pad.rightThumbstickButton, input::GamepadButton::RightStick, held);

    follow(pad.dpad.up, input::GamepadButton::DpadUp, held);
    follow(pad.dpad.down, input::GamepadButton::DpadDown, held);
    follow(pad.dpad.left, input::GamepadButton::DpadLeft, held);
    follow(pad.dpad.right, input::GamepadButton::DpadRight, held);

    follow(pad.leftTrigger, GamepadTriggers::Side::Left, held);
    follow(pad.rightTrigger, GamepadTriggers::Side::Right, held);
    return held;
}

void Gamepads::follow(GCControllerButtonInput* element, input::GamepadButton button, const std::shared_ptr<Held>& held) {
    held->buttons.set(button, element.pressed);

    const std::shared_ptr<Held> followed = held;
    element.pressedChangedHandler = ^(GCControllerButtonInput*, float, BOOL pressed) { BoundaryGuard::run("a button of the gamepad", [&] { followed->buttons.set(button, pressed); }); };
}

void Gamepads::follow(GCControllerButtonInput* element, GamepadTriggers::Side side, const std::shared_ptr<Held>& held) {
    held->triggers.set(side, element.value);

    const std::shared_ptr<Held> followed = held;
    element.valueChangedHandler = ^(GCControllerButtonInput*, float value, BOOL) { BoundaryGuard::run("a trigger of the gamepad", [&] { followed->triggers.set(side, value); }); };
}

void Gamepads::readSticks(GCExtendedGamepad* pad, input::GamepadState& state) {
    // GameController reports up as positive, while the engine follows the screen with down as positive.
    state.axes[static_cast<std::size_t>(input::GamepadAxis::LeftX)] = pad.leftThumbstick.xAxis.value;
    state.axes[static_cast<std::size_t>(input::GamepadAxis::LeftY)] = -pad.leftThumbstick.yAxis.value;
    state.axes[static_cast<std::size_t>(input::GamepadAxis::RightX)] = pad.rightThumbstick.xAxis.value;
    state.axes[static_cast<std::size_t>(input::GamepadAxis::RightY)] = -pad.rightThumbstick.yAxis.value;
}

} // namespace haylen::platform::apple
