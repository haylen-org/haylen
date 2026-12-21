#pragma once

#include <algorithm>

namespace haylen::net {

// A bucket that holds the events of one second at a rate per second, or one event below a rate of one, and refills at the rate, so it takes a burst of a second and then the rate.
class RateLimit final {
  public:
    RateLimit() = default;

    RateLimit(double perSecond, double now) noexcept : rate(perSecond), capacity(std::max(perSecond, 1.0)), tokens(capacity), updatedAt(now) {}

    [[nodiscard]] bool hasRoom(double now) noexcept {
        refill(now);
        return tokens >= 1.0;
    }

    void take() noexcept {
        tokens -= 1.0;
    }

    // Whether the bucket refilled to its capacity, so forgetting it changes nothing.
    [[nodiscard]] bool isFull(double now) noexcept {
        refill(now);
        return tokens >= capacity;
    }

  private:
    void refill(double now) noexcept {
        tokens = std::min(capacity, tokens + ((now - updatedAt) * rate));
        updatedAt = now;
    }

    double rate = 0.0;
    double capacity = 0.0;
    double tokens = 0.0;
    double updatedAt = 0.0;
};

} // namespace haylen::net
