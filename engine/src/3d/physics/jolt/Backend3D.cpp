#include "3d/physics/jolt/Backend3D.hpp"

#include "3d/physics/jolt/CollisionShape3D.hpp"
#include "3d/physics/jolt/Library3D.hpp"
#include "3d/physics/jolt/ShapeBuilder3D.hpp"
#include "3d/physics/jolt/Simulation3D.hpp"
#include "3d/physics/jolt/SoftBodyShape3D.hpp"

namespace haylen::physics3d::jolt {

std::unique_ptr<physics3d::Simulation3D> Backend3D::createSimulation(const WorldSettings3D& settings, core::JobSystem* jobs) {
    Library3D::initialize();
    return std::make_unique<Simulation3D>(settings, jobs);
}

std::shared_ptr<const physics3d::CollisionShape3D> Backend3D::buildShape(const physics3d::CollisionShape3D::Settings& settings) const {
    Library3D::initialize();
    return ShapeBuilder3D::build(settings);
}

std::shared_ptr<const physics3d::SoftBodyShape3D> Backend3D::buildSoftBodyShape(const physics3d::SoftBodyShape3D::Settings& settings) const {
    Library3D::initialize();
    return std::make_shared<const SoftBodyShape3D>(settings);
}

} // namespace haylen::physics3d::jolt
