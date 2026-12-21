#pragma once

#include <jni.h>

#include <cstdint>
#include <memory>
#include <string>

#include "haylen/core/LifetimeSource.hpp"
#include "runtime/android/Jni.hpp"

namespace haylen::platform::android {

// The background tasks that the plugins of Android start through `HaylenBackgroundTask` of the Java side, such as the work of a `Worker` of WorkManager, each behind a handle that the Java side keeps until the task ends. The finish of a task reaches the Java side through `HaylenRuntimeBackgroundTask.finished` on the frame thread.
class PluginBackgroundTasks final {
  public:
    explicit PluginBackgroundTasks(std::shared_ptr<Jni> value);

    // Starts the task in the kernel of the process, which holds the engine for it and starts the app without an activity when none runs, and returns its handle. Throws `std::invalid_argument` for an empty name or seconds that are not positive.
    [[nodiscard]] jlong start(std::string name, float seconds);

    // Expires the task where it still runs, since the system took its time back, and lets its handle go, from any thread.
    static void end(jlong handle);

  private:
    struct Started {
        core::LifetimeSource owner;
        std::uint64_t task = 0;
    };

    std::shared_ptr<Jni> jni;
    Jni::Method finishedMethod;
};

} // namespace haylen::platform::android
