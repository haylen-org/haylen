#include "3d/graphics/MaterialTrack3D.hpp"

#include <format>
#include <optional>
#include <stdexcept>

#include "3d/graphics/MaterialPointer3D.hpp"
#include "haylen/3d/animation/Clip3D.hpp"

namespace haylen::graphics3d {

// A value that changes nothing leaves the material as it is, so a clip that holds a property still makes no new version of the material.
void MaterialTrack3D::apply(const animation::TrackClient::Sample& sample) {
    const gltf::GltfAnimationPointer3D pointer = parse(sample.target);
    Material3D material = copies.getAnimatedMaterial({.tree = sample.tree, .node = sample.node}, pointer.index);
    Material3D::Options options = material.getOptions();
    MaterialPointer3D::write(options, pointer, sample.value);
    if (options != material.getOptions()) {
        material.setOptions(options);
    }
}

math::Vec4 MaterialTrack3D::getRest(std::uint64_t tree, std::uint64_t node, std::string_view target) {
    const gltf::GltfAnimationPointer3D pointer = parse(target);
    const Material3D material = copies.getFileMaterial({.tree = tree, .node = node}, pointer.index);
    return MaterialPointer3D::read(material.getOptions(), pointer);
}

gltf::GltfAnimationPointer3D MaterialTrack3D::parse(std::string_view target) {
    const std::optional<gltf::GltfAnimationPointer3D> pointer = gltf::GltfAnimationPointer3D::parse(target);
    if (!pointer || pointer->object != gltf::GltfAnimationPointer3D::Object::Material) {
        throw std::invalid_argument(std::format("A clip keys \"{}\" with the track \"{}\", which takes the pointer of a property of a material of a glTF file, such as \"/materials/0/pbrMetallicRoughness/baseColorFactor\".", target, animation3d::Clip3D::kMaterialTrack));
    }

    return *pointer;
}

} // namespace haylen::graphics3d
