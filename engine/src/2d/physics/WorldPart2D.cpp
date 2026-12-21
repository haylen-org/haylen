#include "2d/physics/WorldPart2D.hpp"

#include "haylen/2d/physics/World2D.hpp"

namespace haylen::physics2d {

WorldPart2D::~WorldPart2D() {
    world->destroy();
}

} // namespace haylen::physics2d
