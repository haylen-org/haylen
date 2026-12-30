#import "runtime/sdl/apple/ControllerInput.hpp"

#if TARGET_OS_TV
#import <GameController/GameController.h>
#import <UIKit/UIKit.h>

#include <SDL3/SDL_keyboard.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <span>

#include "runtime/NativeWindow.hpp"
#include "runtime/Player.hpp"
#include "runtime/Process.hpp"
#import "runtime/apple/Gamepads.hpp"
#import "runtime/apple/TextInput.hpp"

namespace haylen::platform::sdl::apple {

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

} // namespace haylen::platform::sdl::apple
#endif
