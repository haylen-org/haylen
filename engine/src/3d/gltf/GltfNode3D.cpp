#include "haylen/3d/gltf/GltfNode3D.hpp"

namespace haylen::gltf {

math::Mat4 GltfNode3D::getLocalMatrix() const noexcept {
    if (matrix) {
        return *matrix;
    }

    return math::Mat4::compose(translation, rotation, scale);
}

std::optional<std::size_t> GltfNode3D::findInstanceAttribute(std::string_view attribute) const noexcept {
    return GltfMesh3D::Attribute::find(instanceAttributes, attribute);
}

} // namespace haylen::gltf
