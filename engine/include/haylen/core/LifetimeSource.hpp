#pragma once

#include <memory>

#include "haylen/core/Lifetime.hpp"

namespace haylen::core {

// The owner side of a `Lifetime`, which an object keeps as a member and whose lifetime it hands to what it registers. The lifetime ends when the source ends or is destroyed, and a source that restarts ends the lifetime it gave and gives a new one, for an owner such as a scene that unloads and loads again. Ending the lifetime on the frame thread means that no callback of the owner runs on the frame thread after it.
class LifetimeSource final {
  public:
    LifetimeSource();
    ~LifetimeSource();

    LifetimeSource(const LifetimeSource&) = delete;
    LifetimeSource& operator=(const LifetimeSource&) = delete;

    [[nodiscard]] Lifetime getLifetime() const noexcept {
        return Lifetime(state);
    }

    [[nodiscard]] bool isEnded() const noexcept {
        return state->ended.load(std::memory_order_acquire);
    }

    // Marks the owner as one that is about to end, or takes the mark back when it stays, which `Lifetime::isRetiring` tells.
    void setRetiring(bool value) noexcept;

    void end() noexcept;

    void restart();

  private:
    std::shared_ptr<Lifetime::State> state;
};

} // namespace haylen::core
