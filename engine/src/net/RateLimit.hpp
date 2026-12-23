#pragma once

#include <algorithm>

namespace haylen::net {

// A bucket that holds the events of one second at a rate per second, or one event below a rate of one, and refills at the rate, so it takes a burst of a second and then the rate. An event may cost more than one, such as a message that costs its bytes.
class RateLimit final {
  public:
    RateLimit() = default;

    RateLimit(double perSecond, double now) noexcept : rate(perSecond), capacity(std::max(perSecond, 1.0)), tokens(capacity), updatedAt(now) {}

    // A bucket that holds a burst of its own beside its rate, such as ten events at once and then one every six seconds.
    [[nodiscard]] static RateLimit withBurst(double perSecond, double burst, double now) noexcept {
        RateLimit limit(perSecond, now);
        limit.capacity = burst;
        limit.tokens = burst;
        return limit;
    }

    [[nodiscard]] bool hasRoom(double now, double cost = 1.0) noexcept {
        refill(now);
        return tokens >= cost;
    }

    void take(double cost = 1.0) noexcept {
        tokens -= cost;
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
