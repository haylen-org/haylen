#include "haylen/2d/physics/PhysicsMaterial2D.hpp"

#include <cmath>
#include <stdexcept>

namespace haylen::physics2d {

void PhysicsMaterial2D::validate() const {
    for (const float value : {density, friction, restitution, rollingResistance}) {
        if (!std::isfinite(value) || value < 0.0F) {
            throw std::invalid_argument("A physics material needs a finite density, friction, restitution and rolling resistance of zero or more.");
        }
    }

    if (!std::isfinite(tangentSpeed)) {
        throw std::invalid_argument("A physics material needs a finite tangent speed.");
    }

    if (oneWay && (oneWay->isZero() || !oneWay->isFinite())) {
        throw std::invalid_argument("A one-way direction needs a finite direction that is not zero.");
    }
}

} // namespace haylen::physics2d
