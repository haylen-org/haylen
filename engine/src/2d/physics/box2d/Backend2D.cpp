#include "2d/physics/box2d/Backend2D.hpp"

#include "2d/physics/box2d/Simulation2D.hpp"

namespace haylen::physics2d::box2d {

std::unique_ptr<physics2d::Simulation2D> Backend2D::createSimulation(const WorldSettings2D& settings, core::JobSystem* jobs) {
    return std::make_unique<Simulation2D>(settings, jobs, parallelBodies);
}

} // namespace haylen::physics2d::box2d
