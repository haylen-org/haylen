#pragma once

#include <array>

#include "haylen/math/Mat4.hpp"

namespace haylen::graphics3d {

// The rays along which a view sees its pixels, as the vectors that a program reads: a ray starts at `origin` and runs along `direction`, each with what a pixel to the right and a pixel down adds, counted from the left top corner of the image. The rays of a perspective leave one eye and turn with the pixels, and each runs one meter along the camera over the length of its direction, while those of an orthographic view start side by side and share one direction.
struct ViewRays3D {
    std::array<float, 4> origin{};
    std::array<float, 4> originAcross{};
    std::array<float, 4> originDown{};
    std::array<float, 4> direction{};
    std::array<float, 4> directionAcross{};
    std::array<float, 4> directionDown{};

    // The rays of a view of the size in pixels through its matrices, which start at the distance `start` along the camera.
    [[nodiscard]] static ViewRays3D make(const math::Mat4& viewMatrix, const math::Mat4& projection, int width, int height, float start) noexcept;

    friend bool operator==(const ViewRays3D&, const ViewRays3D&) = default;
};

} // namespace haylen::graphics3d
