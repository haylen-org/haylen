#pragma once

#include "platform/sdl/Runtime.hpp"

namespace haylen::platform::sdl {

// The platform layer of SDL for the life of the process, which the entry of the platform adds to the capabilities of its runtime: the parts of the platform, the command line of the process and the runtime that plays while its window lives. The callbacks of SDL and of the system that carry no data pointer reach it through the process, and UIKit and the browser run the frames after `Runtime::run` returned, so it outlives the runtime.
struct Layer {
    Runtime::Parts parts;
    int commandCount = 0;
    char** commandArguments = nullptr;
    Runtime* running = nullptr;
};

} // namespace haylen::platform::sdl
