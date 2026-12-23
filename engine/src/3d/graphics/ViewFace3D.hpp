#pragma once

#include <cstdint>
#include <vector>

#include "haylen/math/Color.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// A flat convex face in the space of a camera, whose corners run counter-clockwise as the camera sees them and whose plane faces the camera, with the color it shows, sRGB.
struct ViewFace3D {
    // A corner, and whether the side from it to the next corner has a line.
    struct Corner {
        math::Vec3 point{};
        bool edge = false;
    };

    // Where a face lies from a plane.
    enum class Side : std::uint8_t {
        On,
        Front,
        Back,
        Across,
    };

    std::vector<Corner> corners{};
    math::Plane3D plane{};
    math::Color color{};

    // The side of the plane that the face lies on, where a corner nearer to the plane than the tolerance lies on it.
    [[nodiscard]] Side getSide(const math::Plane3D& cut, float tolerance) const noexcept;

    // Cuts a face that lies across the plane into its parts in front of it and behind it. The sides along the cut have no line.
    void split(const math::Plane3D& cut, float tolerance, ViewFace3D& front, ViewFace3D& back) const;
};

} // namespace haylen::graphics3d
