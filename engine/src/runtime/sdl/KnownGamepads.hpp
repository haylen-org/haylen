#pragma once

namespace haylen::platform::sdl {

// The controllers of the desktop that players mapped and that the list of SDL lacks, whose buttons SDL leaves unread without a mapping.
class KnownGamepads final {
  public:
    // Hands SDL the mapping of each one for the system that runs, once its gamepad subsystem started. A mapping that the person gave SDL through `SDL_GAMECONTROLLERCONFIG` keeps its place over the one of the list.
    static void add();
};

} // namespace haylen::platform::sdl
