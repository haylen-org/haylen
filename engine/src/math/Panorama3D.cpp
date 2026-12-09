#include "math/Panorama3D.hpp"

#include <cmath>

#include "haylen/math/Math.hpp"

namespace haylen::math {

Vec3 Panorama3D::getCubeDirection(int face, float u, float v) noexcept {
    switch (face) {
    case 0:
        return {1.0F, -v, -u};
    case 1:
        return {-1.0F, -v, u};
    case 2:
        return {u, 1.0F, v};
    case 3:
        return {u, -1.0F, -v};
    case 4:
        return {u, -v, 1.0F};
    default:
        return {-u, -v, -1.0F};
    }
}

// The polar angle runs from 0 straight up to pi straight down, and the azimuth turns from a full turn at the left edge to 0 at the right one, which puts negative z in the middle.
Vec3 Panorama3D::getEquirectangularDirection(double across, double down) noexcept {
    const double polar = Math::kPi * down;
    const double azimuth = Math::kTau * (1.0 - across);
    const double sine = std::sin(polar);
    return {static_cast<float>(sine * std::sin(azimuth)), static_cast<float>(std::cos(polar)), static_cast<float>(sine * std::cos(azimuth))};
}

} // namespace haylen::math
