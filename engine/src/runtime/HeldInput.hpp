#pragma once

#include <vector>

#include "haylen/platform/Event.hpp"

namespace haylen::platform {

// The keys, the mouse buttons and the fingers that the player holds, and whether the pointer is over the window, as the app heard them, so an app that stops hearing the input lets go of them first.
class HeldInput final {
  public:
    // Follows an input that the app hears.
    void follow(const Event& event);

    // The events that let go of everything held, in the order it was pressed, after which nothing is held: keys and buttons go up, fingers are cancelled and the pointer leaves the window.
    [[nodiscard]] std::vector<Event> release();

    void clear() noexcept;

  private:
    void hold(Event release);
    void letGo(const Event& release) noexcept;
    void followTouches(const Event& event);
    [[nodiscard]] static bool isSamePress(const Event& first, const Event& second) noexcept;

    // The event that ends each press, at the last place of its pointer.
    std::vector<Event> releases;
    bool inside = false;
    bool insideFromPen = false;
};

} // namespace haylen::platform
