#include "3d/physics/WorldPart3D.hpp"

#include <stdexcept>
#include <utility>

#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"

namespace haylen::physics3d {

// The tree asks before it moves its origin, since a step of the world cannot have its bodies moved under it.
WorldPart3D::WorldPart3D(std::shared_ptr<PhysicsWorld3D> held, nodes3d::NodeTree3D& tree) : world(std::move(held)) {
    world->setOrigin(tree.getOrigin());
    // clang-format off
    shifting = tree.originShifting.connect([this] {
        if (world->isStepping()) {
            throw std::logic_error("The origin of a 3D node tree cannot move inside a step of its physics world. Move it before or after the step.");
        }
    });
    shifted = tree.originShifted.connect([this](const nodes3d::OriginShift3D& shift) {
        if (!world->isDestroyed()) {
            world->setOrigin(shift.origin);
        }
    }, {.priority = nodes3d::NodeTree3D::kPhysicsPriority});
    // clang-format on
}

WorldPart3D::~WorldPart3D() {
    shifting.disconnect();
    shifted.disconnect();
    world->destroy();
}

} // namespace haylen::physics3d
