#pragma once

#include <cstdint>

#include "haylen/ui/input/GestureInterest.hpp"
#include "haylen/ui/input/PointerState.hpp"

namespace haylen::ui {

// An area of the UI that hears pointers the way a node does but belongs to no GUI, such as the surface of a sheet or a message, which its owner shows to the GUI layer every frame it draws, with the gestures it wants from a pointer that goes down on it. The owner keeps it in a shared pointer for as long as the area exists, and the GUI layer holds it weakly, so an area that goes away while a pointer holds it simply stops hearing it.
class PointerRegion final {
  public:
    // The part that a region is to its state, since the whole region is one part.
    static constexpr std::uint32_t kWhole = 1;

    [[nodiscard]] const GestureInterest& getInterest() const noexcept {
        return interest;
    }
    void setInterest(const GestureInterest& value) noexcept {
        interest = value;
    }

    [[nodiscard]] PointerState& getState() noexcept {
        return state;
    }
    [[nodiscard]] const PointerState& getState() const noexcept {
        return state;
    }

  private:
    GestureInterest interest;
    PointerState state;
};

} // namespace haylen::ui
