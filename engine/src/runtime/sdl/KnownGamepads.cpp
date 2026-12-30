#include "runtime/sdl/KnownGamepads.hpp"

#include <cstdint>
#include <span>

#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_iostream.h>

#include "core/EmbeddedFiles.hpp"
#include "haylen/core/Log.hpp"

namespace haylen::platform::sdl {

void KnownGamepads::add() {
    const std::span<const std::uint8_t> list = core::EmbeddedFiles::getGamepadMappings();
    if (SDL_AddGamepadMappingsFromIO(SDL_IOFromConstMem(list.data(), list.size()), true) < 0) {
        core::Log::warning("The list of known controllers that this version of Haylen holds could not load, so the app takes a controller only when the system or Haylen knows it by itself. Start the app again, and build it again if this comes back.");
    }
}

} // namespace haylen::platform::sdl
