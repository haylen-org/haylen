#include "haylen/3d/graphics/Impostor3D.hpp"

namespace haylen::graphics3d {

MeshData3D Impostor3D::makeQuad() {
    MeshData3D data;
    data.positions = {{-0.5F, 0.0F, 0.0F}, {0.5F, 0.0F, 0.0F}, {0.5F, 1.0F, 0.0F}, {-0.5F, 1.0F, 0.0F}};
    data.normals = {{0.0F, 0.0F, 1.0F}, {0.0F, 0.0F, 1.0F}, {0.0F, 0.0F, 1.0F}, {0.0F, 0.0F, 1.0F}};
    data.uv0 = {{0.0F, 1.0F}, {1.0F, 1.0F}, {1.0F, 0.0F}, {0.0F, 0.0F}};
    data.indices = {0, 1, 2, 0, 2, 3};
    return data;
}

} // namespace haylen::graphics3d
