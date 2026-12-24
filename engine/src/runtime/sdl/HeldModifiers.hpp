#pragma once

#include <cstdint>

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_keycode.h>

#include "haylen/input/KeyModifiers.hpp"

namespace haylen::platform::sdl {

// The modifier keys that were held as each event entered the queue of SDL. The events of the mouse, the fingers, the pens and the text of SDL carry no modifiers, and SDL tells only those held now, which every key of the frame changed before the app takes the first event of the queue. So a marker in the queue tells each change in front of the first event that it matters to.
class HeldModifiers final {
  public:
    HeldModifiers() = default;
    ~HeldModifiers();

    HeldModifiers(const HeldModifiers&) = delete;
    HeldModifiers& operator=(const HeldModifiers&) = delete;

    // Follows the events that enter the queue from now on, once the events of SDL started.
    void start();

    // Takes the modifiers of a marker that came out of the queue, and returns whether the event was one.
    [[nodiscard]] bool take(const SDL_Event& event) noexcept;

    // The modifiers held as the event that came out of the queue last entered it.
    [[nodiscard]] SDL_Keymod get() const noexcept {
        return held;
    }

    // Corrects the state of SDL with the modifiers that a system names with each of its events, such as those of a key that went down or up while another window had the keyboard, and keeps the side of a key that SDL knows.
    static void correct(input::KeyModifiers modifiers) noexcept;

  private:
    static bool SDLCALL onQueued(void* self, SDL_Event* event);
    [[nodiscard]] static bool needsModifiers(std::uint32_t kind) noexcept;
    void mark(std::uint64_t time) noexcept;

    std::uint32_t type = 0;

    // The modifiers of the last marker that entered the queue, which only the watch reads, since SDL runs its watches one at a time.
    SDL_Keymod queued = SDL_KMOD_NONE;
    SDL_Keymod held = SDL_KMOD_NONE;
};

} // namespace haylen::platform::sdl
