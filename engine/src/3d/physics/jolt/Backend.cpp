#include "3d/physics/jolt/Backend.hpp"

#include "3d/physics/jolt/CollisionShape3D.hpp"
#include "3d/physics/jolt/Library.hpp"
#include "3d/physics/jolt/ShapeBuilder.hpp"
#include "3d/physics/jolt/Simulation.hpp"
#include "3d/physics/jolt/SoftBodyShape3D.hpp"

namespace haylen::physics3d::jolt {

std::unique_ptr<physics3d::Simulation> Backend::createSimulation(const WorldSettings& settings, core::JobSystem* jobs) {
    Library::initialize();
    return std::make_unique<Simulation>(settings, jobs);
}

std::shared_ptr<const physics3d::CollisionShape3D> Backend::buildShape(const physics3d::CollisionShape3D::Settings& settings) const {
    Library::initialize();
    return ShapeBuilder::build(settings);
}

std::shared_ptr<const physics3d::SoftBodyShape3D> Backend::buildSoftBodyShape(const physics3d::SoftBodyShape3D::Settings& settings) const {
    Library::initialize();
    return std::make_shared<const SoftBodyShape3D>(settings);
}

} // namespace haylen::physics3d::jolt
