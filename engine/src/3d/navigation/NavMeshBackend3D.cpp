#include "haylen/3d/navigation/NavMeshBackend3D.hpp"

namespace haylen::navigation3d {

NavigationCapabilities3D NavMeshBackend3D::getCapabilities() const noexcept {
    return {.files = true, .walls = true, .randomPoints = true, .obstacles = true, .links = true, .rebuilds = true, .triangles = true, .crowds = true, .debugDrawing = true};
}

} // namespace haylen::navigation3d
