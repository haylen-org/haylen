#include "3d/graphics/SoundTrack3D.hpp"

#include <format>
#include <optional>
#include <stdexcept>

#include "haylen/3d/animation/Clip3D.hpp"

namespace haylen::graphics3d {

void SoundTrack3D::apply(const animation::TrackClient::Sample& sample) {
    voices.write({.tree = sample.tree, .node = sample.node}, parse(sample.target), sample.value.x);
}

math::Vec4 SoundTrack3D::getRest(std::uint64_t tree, std::uint64_t node, std::string_view target) {
    return {voices.read({.tree = tree, .node = node}, parse(target)), 0.0F, 0.0F, 0.0F};
}

gltf::GltfAnimationPointer3D SoundTrack3D::parse(std::string_view target) {
    using Object = gltf::GltfAnimationPointer3D::Object;
    const std::optional<gltf::GltfAnimationPointer3D> pointer = gltf::GltfAnimationPointer3D::parse(target);
    if (!pointer || (pointer->object != Object::AudioSource && pointer->object != Object::AudioNode)) {
        throw std::invalid_argument(std::format("A clip keys \"{}\" with the track \"{}\", which takes the pointer of a property of a source or of a node of an audio graph of a glTF file, such as \"/extensions/KHR_audio_graph/graphs/0/nodes/0/params/gain\".", target, animation3d::Clip3D::kSoundTrack));
    }

    return *pointer;
}

} // namespace haylen::graphics3d
