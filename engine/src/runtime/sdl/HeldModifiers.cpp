#include "runtime/sdl/HeldModifiers.hpp"

#include <array>
#include <utility>

#include <SDL3/SDL_keyboard.h>

#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::platform::sdl {

HeldModifiers::~HeldModifiers() {
    SDL_RemoveEventWatch(&HeldModifiers::onQueued, this);
}

void HeldModifiers::start() {
    type = SDL_RegisterEvents(1);
    SDL_AddEventWatch(&HeldModifiers::onQueued, this);
}

bool HeldModifiers::take(const SDL_Event& event) noexcept {
    if (type == 0 || event.type != type) {
        return false;
    }

    held = static_cast<SDL_Keymod>(event.user.code);
    return true;
}

void HeldModifiers::correct(input::KeyModifiers modifiers) noexcept {
    const std::array<std::pair<bool, std::pair<SDL_Keymod, SDL_Keymod>>, 4> keys{{
        {modifiers.shift, {SDL_KMOD_SHIFT, SDL_KMOD_LSHIFT}},
        {modifiers.control, {SDL_KMOD_CTRL, SDL_KMOD_LCTRL}},
        {modifiers.alt, {SDL_KMOD_ALT, SDL_KMOD_LALT}},
        {modifiers.super, {SDL_KMOD_GUI, SDL_KMOD_LGUI}},
    }};

    std::uint32_t state = SDL_GetModState();
    for (const auto& [down, sides] : keys) {
        const auto [both, left] = sides;
        if (!down) {
            state &= ~std::uint32_t{both};
        } else if ((state & both) == 0U) {
            state |= left;
        }
    }

    SDL_SetModState(static_cast<SDL_Keymod>(state));
}

// SDL hands each event to its watches before the event enters the queue, so the marker enters in front of it.
bool HeldModifiers::onQueued(void* self, SDL_Event* event) {
    // clang-format off
    return BoundaryGuard::run(__func__, true, [&]() -> bool {
        if (needsModifiers(event->type)) {
            static_cast<HeldModifiers*>(self)->mark(event->common.timestamp);
        }

        return true;
    });
    // clang-format on
}

bool HeldModifiers::needsModifiers(std::uint32_t kind) noexcept {
    switch (kind) {
    case SDL_EVENT_TEXT_INPUT:
    case SDL_EVENT_MOUSE_MOTION:
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
    case SDL_EVENT_MOUSE_WHEEL:
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_CANCELED:
    case SDL_EVENT_PEN_MOTION:
        return true;
    default:
        return false;
    }
}

// A queue that is full refuses the event after the marker too, and the next event marks the change again.
void HeldModifiers::mark(std::uint64_t time) noexcept {
    const SDL_Keymod now = SDL_GetModState();
    if (now == queued) {
        return;
    }

    SDL_Event marker{};
    marker.user.type = type;
    marker.user.timestamp = time;
    marker.user.code = now;
    if (SDL_PeepEvents(&marker, 1, SDL_ADDEVENT, 0, 0) == 1) {
        queued = now;
    }
}

} // namespace haylen::platform::sdl
