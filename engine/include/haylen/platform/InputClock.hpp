#pragma once

#include <cstdint>
#include <functional>

namespace haylen::platform {

// The one clock that times the input of every platform: the steady clock of the standard library in nanoseconds, which only grows, so the times of one press compare whatever platform took them, such as the samples that give the speed of a finger. A platform turns the time that its system gave an input into this clock by the age of the input, which it reads in the clock of its system as it hands the input over, so the two clocks never need a common origin.
class InputClock final {
  public:
    // Tells the moment that counts as now for the input of an app, in nanoseconds of this clock, which is `now` on every platform. A runtime that plays its frames faster or slower than time passes, such as the one of the tests, names a source that moves with its frames, so the age of an input never depends on how fast the machine plays them.
    using Source = std::function<std::uint64_t()>;

    [[nodiscard]] static std::uint64_t now() noexcept;

    // The time `age` nanoseconds before now, which an input that its system stamped that long ago takes.
    [[nodiscard]] static std::uint64_t ago(std::int64_t age) noexcept;

    [[nodiscard]] static double toSeconds(std::uint64_t time) noexcept;
};

} // namespace haylen::platform
