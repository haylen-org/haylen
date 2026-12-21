#include "3d/physics/WorldPart3D.hpp"

#include "haylen/3d/physics/World.hpp"

namespace haylen::physics3d {

WorldPart3D::~WorldPart3D() {
    world->destroy();
}

} // namespace haylen::physics3d
