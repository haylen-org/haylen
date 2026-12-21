#pragma once

#include <span>
#include <vector>

#include "haylen/math/Polygon2D.hpp"

namespace haylen::platform::linux {

// The input region of a Wayland surface, which the compositor takes as rectangles alone, from the outlines where the app keeps the mouse. It compiles on every platform, so the tests of every host check it.
class WaylandInputRegion final {
  public:
    // A rectangle of the region in the points of the surface.
    struct Rectangle {
        int x = 0;
        int y = 0;
        int width = 0;
        int height = 0;

        [[nodiscard]] bool operator==(const Rectangle&) const = default;
    };

    // Fills the outlines in framebuffer pixels by the nonzero rule, as the input shape of X11 does, with rows one point high at the scale of the window, and joins the rows whose spans match into one rectangle.
    [[nodiscard]] static std::vector<Rectangle> fill(std::span<const math::Polygon2D::Outline> outlines, float scale);

  private:
    struct Crossing {
        float x = 0.0F;
        int winding = 0;
    };

    struct Span {
        int start = 0;
        int end = 0;

        [[nodiscard]] bool operator==(const Span&) const = default;
    };

    [[nodiscard]] static std::vector<Span> readRow(std::span<const math::Polygon2D::Outline> outlines, float scale, float y);
};

} // namespace haylen::platform::linux
