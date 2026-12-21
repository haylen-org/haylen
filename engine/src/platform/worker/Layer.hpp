#pragma once

namespace haylen::platform::worker {

class Runtime;

// The worker layer for the life of the process, which the entry of the page adds to the capabilities of its runtime in the Worker mode: the runtime that plays while its window lives, which the messages of the page reach through the process. The worker plays on after `Runtime::run` returned, so it outlives every call of the entry.
struct Layer {
    Runtime* running = nullptr;
};

} // namespace haylen::platform::worker
