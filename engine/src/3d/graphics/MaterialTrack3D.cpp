#include "3d/graphics/MaterialTrack3D.hpp"

#include <array>
#include <format>
#include <optional>
#include <stdexcept>

#include "3d/gltf/PointerRange.hpp"
#include "3d/graphics/MaterialPointer3D.hpp"
#include "haylen/3d/animation/Clip3D.hpp"

namespace haylen::graphics3d {

// The curve between two keys may pass the values that a property takes, such as a spline that swings past a roughness of 1, which the material would refuse, so the property takes the nearest of its values. A value that changes nothing leaves the material as it is, so a clip that holds a property still makes no new version of the material.
void MaterialTrack3D::apply(const animation::TrackClient::Sample& sample) {
    const gltf::AnimationPointer pointer = parse(sample.target);
    Material3D material = copies.getAnimatedMaterial({.tree = sample.tree, .node = sample.node}, pointer.index);
    Material3D::Options options = material.getOptions();
    math::Vec4 value = sample.value;
    if (const std::optional<gltf::PointerRange> range = gltf::PointerRange::find(pointer.property)) {
        std::array<float, 4> numbers{value.x, value.y, value.z, value.w};
        range->clamp(numbers);
        value = {numbers[0], numbers[1], numbers[2], numbers[3]};
    }

    MaterialPointer3D::write(options, pointer, value);
    if (options != material.getOptions()) {
        material.setOptions(options);
    }
}

math::Vec4 MaterialTrack3D::getRest(std::uint64_t tree, std::uint64_t node, std::string_view target) {
    const gltf::AnimationPointer pointer = parse(target);
    const Material3D material = copies.getFileMaterial({.tree = tree, .node = node}, pointer.index);
    return MaterialPointer3D::read(material.getOptions(), pointer);
}

gltf::AnimationPointer MaterialTrack3D::parse(std::string_view target) {
    const std::optional<gltf::AnimationPointer> pointer = gltf::AnimationPointer::parse(target);
    if (!pointer || pointer->object != gltf::AnimationPointer::Object::Material) {
        throw std::invalid_argument(std::format("A clip keys \"{}\" with the track \"{}\", which takes the pointer of a property of a material of a glTF file, such as \"/materials/0/pbrMetallicRoughness/baseColorFactor\".", target, animation3d::Clip3D::kMaterialTrack));
    }

    return *pointer;
}

} // namespace haylen::graphics3d
