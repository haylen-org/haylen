#pragma once

#include "haylen/math/Vec3.hpp"

namespace haylen::math {

// The directions of the two layouts of an image of every direction around a point, which the projections of spherical harmonics read and the panoramas of 3D views write: the six faces of a cube in the order positive x, negative x, positive y, negative y, positive z and negative z, with the rows of each face from the top, as graphics APIs lay out cube textures, and an equirectangular image whose rows run from straight up to straight down and whose middle column looks forward, along negative z, turning right toward its right edge.
class Panorama3D final {
  public:
    static constexpr int kCubeFaces = 6;

    // Returns the direction of the point at `u` to the right and `v` down from the middle of a face, each from -1 to 1, which looks along the axis of the face.
    [[nodiscard]] static Vec3 getCubeDirection(int face, float u, float v) noexcept;

    // Returns the direction of length one of the point at `across` from the left edge and `down` from the top edge of an equirectangular image, each from 0 to 1.
    [[nodiscard]] static Vec3 getEquirectangularDirection(double across, double down) noexcept;
};

} // namespace haylen::math
