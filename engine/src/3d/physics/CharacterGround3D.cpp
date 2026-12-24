#include "haylen/3d/physics/CharacterGround3D.hpp"

#include <algorithm>

#include "haylen/3d/physics/PhysicsWorld3D.hpp"

namespace haylen::physics3d {

CharacterGround3D CharacterGround3D::resolve(PhysicsWorld3D& world, const Found& found) {
    CharacterGround3D ground{.state = found.state, .position = found.position, .normal = found.normal, .velocity = found.velocity, .body = std::nullopt};
    if (found.body) {
        const Body3D standingOn{&world, world.getKey(), *found.body};
        if (standingOn.isValid()) {
            ground.body = standingOn;
        }
    }

    return ground;
}

} // namespace haylen::physics3d
