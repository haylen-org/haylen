#include "haylen/2d/navigation/NavMeshBackend2D.hpp"

namespace haylen::navigation2d {

NavigationCapabilities2D NavMeshBackend2D::getCapabilities() const noexcept {
    return {.files = true, .walls = true, .randomPoints = true, .obstacles = true, .links = true, .rebuilds = true, .triangles = true, .crowds = true, .debugDrawing = true};
}

} // namespace haylen::navigation2d
