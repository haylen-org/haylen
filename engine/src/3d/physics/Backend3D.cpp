#include "haylen/3d/physics/Backend3D.hpp"

namespace haylen::physics3d {

PhysicsCapabilities3D Backend3D::getCapabilities() const noexcept {
    return {.joints = true, .jointDrives = true, .articulations = true, .ignoredPairs = true, .rayQueries = true, .shapeQueries = true, .contactFilter = true, .characters = true, .rigidCharacters = true, .wheeledVehicles = true, .trackedVehicles = true, .softBodies = true, .buoyancy = true, .snapshots = true, .mutableCompounds = true, .motionLocks = true, .motionQuality = true, .combineRules = true, .originShift = true, .debugDrawing = true};
}

std::shared_ptr<const CollisionShape3D> Backend3D::createShape(const CollisionShape3D::Settings& settings) const {
    settings.validate(getName());
    return buildShape(settings);
}

std::shared_ptr<const SoftBodyShape3D> Backend3D::createSoftBodyShape(const SoftBodyShape3D::Settings& settings) const {
    settings.validate();
    return buildSoftBodyShape(settings);
}

} // namespace haylen::physics3d
