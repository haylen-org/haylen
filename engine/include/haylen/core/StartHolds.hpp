#pragma once

#include <string>
#include <vector>

#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::core {

// The holds that keep an app from starting while the engine and its plugins run frames, such as while the content that the app needs downloads or a plugin signs in. The app starts in the first frame after the last hold ends, or at once when nothing holds it.
class StartHolds final {
  public:
    struct Options {
        // The owner whose end ends the hold.
        Lifetime owner{};

        // The longest the hold keeps the start, in seconds of the clock of the engine, after which the log names the reason and the app starts, or 0 for a hold without a bound.
        double seconds = 0.0;

        // What the hold waits for, such as "the content that the app needs to start".
        std::string reason{};
    };

    explicit StartHolds(const FrameClock& frameClock) noexcept : clock(frameClock) {}

    StartHolds(const StartHolds&) = delete;
    StartHolds& operator=(const StartHolds&) = delete;

    // Keeps the app from starting until the owner ends or the bound passes. Throws `std::invalid_argument` for an owner that ended or that belongs to nothing, which would hold the start for ever, for a hold without a reason and for a negative bound.
    void hold(Options options);

    // Whether a hold still keeps the app from starting, which drops the holds that ended and logs the reason of each one whose bound passed.
    [[nodiscard]] bool isHeld();

  private:
    struct Held {
        Lifetime owner;
        double until = 0.0;
        std::string reason;
    };

    const FrameClock& clock;
    std::vector<Held> holds;
};

} // namespace haylen::core
