#import "runtime/sdl/apple/ControllerInput.hpp"

#if TARGET_OS_TV
#import <GameController/GameController.h>
#import <UIKit/UIKit.h>

#include <SDL3/SDL_keyboard.h>

#include <algorithm>
#include <span>

#include "haylen/platform/BoundaryGuard.hpp"
#include "runtime/NativeWindow.hpp"
#include "runtime/Player.hpp"
#include "runtime/Process.hpp"
#import "runtime/apple/Gamepads.hpp"
#import "runtime/apple/TextInput.hpp"
#include "runtime/sdl/Runtime.hpp"

namespace haylen::platform::sdl::apple {

void ControllerInput::watch(Runtime& target) {
    runtime = &target;
    for (GCController* controller in GCController.controllers) {
        watchRemote((__bridge const void*)controller);
    }

    [NSNotificationCenter.defaultCenter addObserverForName:GCControllerDidConnectNotification object:nil queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification* notification) { BoundaryGuard::run("GCControllerDidConnectNotification", [this, notification] { watchRemote((__bridge const void*)notification.object); }); }];
}

void ControllerInput::follow() {
    platform::Process::getCurrent().getCapabilities().get<platform::apple::TextInput>().followKeyboard();
    route.follow(getWantedSide(), isButtonDown());
    platform::Process::getCurrent().getCapabilities().get<platform::apple::Gamepads>().setMuted(route.getSide() == ControllerRoute::Side::Keyboard);

    UIWindow* window = (__bridge UIWindow*)NativeWindow::getHandle();
    GCEventViewController* controller = (GCEventViewController*)window.rootViewController;
    const BOOL reaching = route.getSide() != ControllerRoute::Side::App ? YES : NO;
    if (controller.controllerUserInteractionEnabled != reaching) {
        controller.controllerUserInteractionEnabled = reaching;
    }
}

ControllerRoute::Side ControllerInput::getWantedSide() {
    if (platform::Process::getCurrent().getCapabilities().get<platform::apple::TextInput>().isKeyboardUp()) {
        return ControllerRoute::Side::Keyboard;
    }

    return Player::isBackToSystem() ? ControllerRoute::Side::System : ControllerRoute::Side::App;
}

// SDL makes these keys of the presses that UIKit receives, and takes a key that never came up for a repeat of the same press.
bool ControllerInput::isButtonDown() {
    static constexpr std::array kPressKeys{SDL_SCANCODE_RETURN, SDL_SCANCODE_ESCAPE, SDL_SCANCODE_PAUSE, SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT};
    int count = 0;
    const bool* states = SDL_GetKeyboardState(&count);
    const std::span<const bool> keys(states, static_cast<std::size_t>(count));
    return platform::Process::getCurrent().getCapabilities().get<platform::apple::Gamepads>().isButtonDown() || std::ranges::any_of(kPressKeys, [keys](SDL_Scancode key) { return keys[static_cast<std::size_t>(key)]; });
}

// The remote is the controller with the micro gamepad profile alone, and a gamepad keeps its buttons as the buttons of a gamepad.
void ControllerInput::watchRemote(const void* handle) {
    GCController* controller = (__bridge GCController*)handle;
    GCMicroGamepad* remote = controller.microGamepad;
    if (remote == nil || controller.extendedGamepad != nil) {
        return;
    }

    remote.buttonMenu.pressedChangedHandler = ^(GCControllerButtonInput*, float, BOOL pressed) { BoundaryGuard::run("a button of the remote", [&] { press(kMenu, pressed == YES); }); };
    remote.buttonA.pressedChangedHandler = ^(GCControllerButtonInput*, float, BOOL pressed) { BoundaryGuard::run("a button of the remote", [&] { press(kSelect, pressed == YES); }); };
    remote.buttonX.pressedChangedHandler = ^(GCControllerButtonInput*, float, BOOL pressed) { BoundaryGuard::run("a button of the remote", [&] { press(kPlayPause, pressed == YES); }); };
}

// A press that UIKit receives reaches the app through UIKit, so only the presses that UIKit does not receive post their keys.
void ControllerInput::press(std::size_t index, bool pressed) {
    Button& button = buttons[index];
    if (pressed) {
        const bool leaving = platform::Process::getCurrent().getCapabilities().get<platform::apple::TextInput>().isKeyboardLeaving();
        button.posted = route.takesPress(button.fromBackButton, leaving, Player::isBackToSystem());
    }

    if (!button.posted) {
        return;
    }

    button.posted = pressed;
    runtime->post({.type = pressed ? Event::Type::KeyDown : Event::Type::KeyUp, .key = button.key, .fromBackButton = button.fromBackButton});
}

} // namespace haylen::platform::sdl::apple
#endif
