#pragma once

namespace haylen::platform::headless {

// What the system hands the first thread of a program without a window between two frames, which a window takes with its events: on a Mac the tasks of the main dispatch queue and the sources and timers of the main run loop, where Apple frameworks and SDKs of plugins answer. The other desktops hand such a program nothing.
class SystemEvents {
  public:
    // Runs what waits and returns at once when nothing does.
    static void deliver();
};

} // namespace haylen::platform::headless
