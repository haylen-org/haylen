#include "nodes/OwnedWorld.hpp"

#include <utility>

namespace haylen::lua::nodes {

void OwnedWorld::disconnect() {
    if (const std::shared_ptr<haylen::nodes::World> owned = std::exchange(world, {})) {
        owned->destroy();
    }
}

bool OwnedWorld::isConnected() const noexcept {
    return world != nullptr && !world->isDestroyed();
}

} // namespace haylen::lua::nodes
