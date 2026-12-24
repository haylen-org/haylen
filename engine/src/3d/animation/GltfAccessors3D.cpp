#include "3d/animation/GltfAccessors3D.hpp"

#include <format>

#include "haylen/3d/gltf/AccessorReader3D.hpp"
#include "haylen/3d/gltf/GltfReadError3D.hpp"

namespace haylen::animation3d {

std::vector<float> GltfAccessors3D::readFloats(const gltf::GltfDocument3D& document, std::size_t accessor, const std::string& owner) {
    if (accessor >= document.accessors.size()) {
        fail(accessor, owner);
    }

    return gltf::AccessorReader3D::readFloats(document, accessor);
}

std::vector<std::uint32_t> GltfAccessors3D::readUnsigned(const gltf::GltfDocument3D& document, std::size_t accessor, const std::string& owner) {
    if (accessor >= document.accessors.size()) {
        fail(accessor, owner);
    }

    const gltf::GltfAccessor3D& source = document.accessors[accessor];
    const bool integers = source.componentType == gltf::GltfAccessor3D::ComponentType::UnsignedByte || source.componentType == gltf::GltfAccessor3D::ComponentType::UnsignedShort || source.componentType == gltf::GltfAccessor3D::ComponentType::UnsignedInt;
    if (!integers || source.normalized) {
        throw gltf::GltfReadError3D(gltf::GltfReadError3D::Problem::AccessorFormat, std::format("The accessor {} of {} holds numbers other than whole unsigned numbers. Export the model again from the tool that made it, so it follows glTF 2.0.", accessor, owner));
    }

    return gltf::AccessorReader3D::readUnsigned(document, accessor);
}

void GltfAccessors3D::fail(std::size_t accessor, const std::string& owner) {
    throw gltf::GltfReadError3D(gltf::GltfReadError3D::Problem::InvalidIndex, std::format("The {} names accessor {}, which the file lacks. Export the model again from the tool that made it, so it follows glTF 2.0.", owner, accessor));
}

} // namespace haylen::animation3d
