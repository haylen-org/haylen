#pragma once

#include <functional>
#include <mutex>
#include <string>
#include <vector>

#include "haylen/core/Lifetime.hpp"

namespace haylen::core {

// The holds that keep the engine of the process running, also without a window, such as the car display of CarPlay, a media service that a car connects to or a message from a watch. The platform runtime starts an engine at the first hold when none runs, and ends it once no hold and no window lasts. Any thread holds and reads them.
class EngineHolds final {
  public:
    EngineHolds() = default;
    EngineHolds(const EngineHolds&) = delete;
    EngineHolds& operator=(const EngineHolds&) = delete;

    // Keeps the engine running until the owner ends, and calls the function of `setWake` on this thread. Throws `std::invalid_argument` for an owner that ended or that belongs to nothing, which would hold the engine for ever, and for a hold without a reason.
    void hold(std::string reason, Lifetime owner);

    // Whether a hold still lasts, which drops the holds whose owner ended.
    [[nodiscard]] bool isHeld();

    // The reason of the oldest hold that lasts besides the holds of background tasks, or `BackgroundTasks::kLaunchReason` while only those last, or an empty text when none does.
    [[nodiscard]] std::string getReason();

    // Sets the function that each new hold calls, which the platform runtime installs to start an engine or to wake its frame thread.
    void setWake(std::function<void()> value);

  private:
    struct Held {
        std::string reason;
        Lifetime owner;
    };

    void dropEnded();

    std::mutex mutex;
    std::vector<Held> holds;
    std::function<void()> wake;
};

} // namespace haylen::core
