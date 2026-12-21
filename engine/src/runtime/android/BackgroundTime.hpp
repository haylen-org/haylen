#pragma once

#include <functional>
#include <memory>
#include <mutex>

#include "runtime/android/Jni.hpp"

namespace haylen::platform::android {

class Runtime;

// The time that Android gives an app in the background while any hold of `BackgroundHoldsService` lasts, as the expedited job of `dev.haylen.HaylenBackgroundHolds`, which keeps the process active from Android 12 on. The system ends that time when it stops the job, which runs the expiry on a thread of the job. Android 11 and earlier have no expedited jobs, so there the time is the time that Android lets the process run.
class BackgroundTime final {
  public:
    BackgroundTime(std::shared_ptr<Jni> value, std::shared_ptr<Runtime> frames);

    // Asks Android for time in the background, and answers whether it gives it. The end lets that time go, from any thread.
    [[nodiscard]] bool begin(std::function<void()> expired);
    void end();

    // Runs the expiry of the time that the stopped job held.
    void expire();

    // Runs the task on the frame thread in order with the messages of the activity, or at once while the frame thread does not run.
    void post(std::function<void()> task);

  private:
    std::shared_ptr<Jni> jni;
    std::shared_ptr<Runtime> runtime;
    Jni::Method beginMethod;
    Jni::Method endMethod;
    std::mutex mutex;
    std::function<void()> expiry;
};

} // namespace haylen::platform::android
