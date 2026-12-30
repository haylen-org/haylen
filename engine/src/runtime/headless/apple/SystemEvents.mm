#include "runtime/headless/SystemEvents.hpp"

#include <CoreFoundation/CoreFoundation.h>

namespace haylen::platform::headless {

// One pass of the run loop without a wait takes every task that the main queue holds, and the pool frees what those tasks left to a pool of the system, as the one of an app with a window does.
void SystemEvents::deliver() {
    @autoreleasepool {
        static_cast<void>(CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.0, false));
    }
}

} // namespace haylen::platform::headless
