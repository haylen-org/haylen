#import "runtime/sdl/apple/RawMouse.hpp"

#if TARGET_OS_OSX
#import <GameController/GameController.h>

#include <SDL3/SDL_mouse.h>

#include "haylen/platform/BoundaryGuard.hpp"
#include "haylen/platform/Event.hpp"
#include "runtime/sdl/Runtime.hpp"

namespace haylen::platform::sdl::apple {

// GameController calls the handlers of the mice on the main queue. The handlers stay on every mouse from the first request on and report only while the lock asks for the raw movement.
void RawMouse::follow(bool value) {
    following = value;
    if (!value || watching) {
        return;
    }

    watching = true;
    for (GCMouse* mouse in GCMouse.mice) {
        watch((__bridge const void*)mouse);
    }

    [NSNotificationCenter.defaultCenter addObserverForName:GCMouseDidConnectNotification object:nil queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification* notification) { BoundaryGuard::run("GCMouseDidConnectNotification", [this, notification] { watch((__bridge const void*)notification.object); }); }];
}

// GameController counts up as the mouse moves away from the person, while the window counts down, so the move turns its vertical count.
void RawMouse::watch(const void* handle) {
    GCMouse* mouse = (__bridge GCMouse*)handle;
    mouse.mouseInput.mouseMovedHandler = ^(GCMouseInput*, float deltaX, float deltaY) { BoundaryGuard::run("the raw movement of a mouse", [this, deltaX, deltaY] { move({deltaX, -deltaY}); }); };
}

// The move keeps the place of the pointer that SDL holds, which the moves of SDL before it in the queue reached, so it moves nothing but the raw delta.
void RawMouse::move(math::Vec2 counts) const {
    Runtime* runtime = Runtime::find();
    if (!following || runtime == nullptr) {
        return;
    }

    float x = 0.0F;
    float y = 0.0F;
    SDL_GetMouseState(&x, &y);
    const float density = runtime->getWindow().getCoordinateScale();
    runtime->post({.type = Event::Type::MouseMove, .position = {x * density, y * density}, .rawDelta = counts});
}

} // namespace haylen::platform::sdl::apple
#endif
