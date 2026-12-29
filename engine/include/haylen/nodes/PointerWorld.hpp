#pragma once

#include "haylen/ui/input/PointerEvent.hpp"

namespace haylen::nodes {

// What pointers reach through the views on the screen that show it, such as the render world of a 3D tree or the nodes of a 2D tree, which holds the pointers that press or hover over something of its own.
class PointerWorld {
  public:
    virtual ~PointerWorld() = default;

    // Whether something of it holds the press of a pointer or hovers under one, so a caller that hands out pointers asks it about no other.
    [[nodiscard]] virtual bool hasPointers() const noexcept = 0;

    // Whether what holds the pointer, or its wheel for an event of that kind, keeps it to itself, so the controls of cameras and the gameplay leave it, and false for a pointer that nothing holds.
    [[nodiscard]] virtual bool isUsingPointer(const ui::PointerEvent& event) const = 0;

    // Ends what a pointer does here, by an event of the kind `Leave` or `Cancel`, once no view shows the place where it is.
    virtual void dropPointer(const ui::PointerEvent& event) = 0;
};

} // namespace haylen::nodes
