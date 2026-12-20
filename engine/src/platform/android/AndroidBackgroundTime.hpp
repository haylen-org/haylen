#pragma once

#include <functional>
#include <mutex>

namespace haylen::platform {

// The time that Android gives an app in the background while any hold of `BackgroundHoldsService` lasts, as the expedited job of `HaylenBackgroundHolds`, which keeps the process active from Android 12 on. The system ends that time when it stops the job, which runs the expiry on a thread of the job. Android 11 and earlier have no expedited jobs, so there the time is the time that Android lets the process run.
class AndroidBackgroundTime final {
  public:
    [[nodiscard]] static bool begin(std::function<void()> expired);
    static void end();

    // Runs the expiry of the time that the stopped job held.
    static void expire();

    // Runs the task on the frame thread in order with the messages of the activity, or at once while the frame thread does not run.
    static void post(std::function<void()> task);

  private:
    static std::mutex mutex;
    static std::function<void()> expiry;
};

} // namespace haylen::platform
