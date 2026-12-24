#include "haylen/2d/physics/Backend2D.hpp"

namespace haylen::physics2d {

PhysicsCapabilities2D Backend2D::getCapabilities() const noexcept {
    return {.joints = true, .rayQueries = true, .shapeQueries = true, .contacts = true, .contactFilter = true, .shapeParts = true, .characters = true, .snapshots = true, .oneWayPlatforms = true, .motionLocks = true, .massSettings = true, .mutableCompounds = true, .debugDrawing = true};
}

} // namespace haylen::physics2d
