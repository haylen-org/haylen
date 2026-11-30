#include "3d/animation/GltfAccessors3D.hpp"

#include <format>

#include "haylen/3d/gltf/AccessorReader.hpp"
#include "haylen/3d/gltf/ReadError.hpp"

namespace haylen::animation3d {

std::vector<float> GltfAccessors3D::readFloats(const gltf::Document& document, std::size_t accessor, const std::string& owner) {
    if (accessor >= document.accessors.size()) {
        fail(accessor, owner);
    }

    return gltf::AccessorReader::readFloats(document, accessor);
}

std::vector<std::uint32_t> GltfAccessors3D::readUnsigned(const gltf::Document& document, std::size_t accessor, const std::string& owner) {
    if (accessor >= document.accessors.size()) {
        fail(accessor, owner);
    }

    const gltf::Accessor& source = document.accessors[accessor];
    const bool integers = source.componentType == gltf::Accessor::ComponentType::UnsignedByte || source.componentType == gltf::Accessor::ComponentType::UnsignedShort || source.componentType == gltf::Accessor::ComponentType::UnsignedInt;
    if (!integers || source.normalized) {
        throw gltf::ReadError(gltf::ReadError::Problem::AccessorFormat, std::format("The accessor {} of {} holds numbers other than whole unsigned numbers. Export the model again from the tool that made it, so it follows glTF 2.0.", accessor, owner));
    }

    return gltf::AccessorReader::readUnsigned(document, accessor);
}

void GltfAccessors3D::fail(std::size_t accessor, const std::string& owner) {
    throw gltf::ReadError(gltf::ReadError::Problem::InvalidIndex, std::format("The {} names accessor {}, which the file lacks. Export the model again from the tool that made it, so it follows glTF 2.0.", owner, accessor));
}

} // namespace haylen::animation3d
