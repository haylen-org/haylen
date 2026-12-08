#import "platform/sdl/apple/AppleControllerInput.hpp"

#if TARGET_OS_TV
#import <GameController/GameController.h>
#import <UIKit/UIKit.h>

#include "platform/NativeWindow.hpp"
#include "platform/Player.hpp"
#include "platform/sdl/Runtime.hpp"

namespace haylen::platform::sdl {

Runtime* AppleControllerInput::runtime = nullptr;
std::array<AppleControllerInput::Button, 3> AppleControllerInput::buttons{{
    {.key = input::Key::Escape, .fromBackButton = true},
    {.key = input::Key::Enter},
    {.key = input::Key::Pause},
}};

void AppleControllerInput::watch(Runtime& target) {
    runtime = &target;
    for (GCController* controller in GCController.controllers) {
        watchRemote((__bridge const void*)controller);
    }

    [NSNotificationCenter.defaultCenter addObserverForName:GCControllerDidConnectNotification object:nil queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification* notification) { watchRemote((__bridge const void*)notification.object); }];
}

void AppleControllerInput::follow() {
    UIWindow* window = (__bridge UIWindow*)NativeWindow::getHandle();
    GCEventViewController* controller = (GCEventViewController*)window.rootViewController;
    const BOOL reaching = Player::isBackToSystem() ? YES : NO;
    if (controller.controllerUserInteractionEnabled != reaching) {
        controller.controllerUserInteractionEnabled = reaching;
    }
}

// The remote is the controller with the micro gamepad profile alone, and a gamepad keeps its buttons as the buttons of a gamepad.
void AppleControllerInput::watchRemote(const void* handle) {
    GCController* controller = (__bridge GCController*)handle;
    GCMicroGamepad* remote = controller.microGamepad;
    if (remote == nil || controller.extendedGamepad != nil) {
        return;
    }

    remote.buttonMenu.pressedChangedHandler = ^(GCControllerButtonInput*, float, BOOL pressed) { press(kMenu, pressed == YES); };
    remote.buttonA.pressedChangedHandler = ^(GCControllerButtonInput*, float, BOOL pressed) { press(kSelect, pressed == YES); };
    remote.buttonX.pressedChangedHandler = ^(GCControllerButtonInput*, float, BOOL pressed) { press(kPlayPause, pressed == YES); };
}

// A press that UIKit receives reaches the app through UIKit, so only the presses that UIKit does not receive post their keys.
void AppleControllerInput::press(std::size_t index, bool pressed) {
    Button& button = buttons[index];
    if (pressed) {
        button.posted = !isReachingUiKit();
    }

    if (!button.posted) {
        return;
    }

    button.posted = pressed;
    runtime->post({.type = pressed ? Event::Type::KeyDown : Event::Type::KeyUp, .key = button.key, .fromBackButton = button.fromBackButton});
}

bool AppleControllerInput::isReachingUiKit() {
    UIWindow* window = (__bridge UIWindow*)NativeWindow::getHandle();
    GCEventViewController* controller = (GCEventViewController*)window.rootViewController;
    return controller.controllerUserInteractionEnabled == YES;
}

} // namespace haylen::platform::sdl
#endif
