#include "3d/graphics/VideoTrack3D.hpp"

#include <format>
#include <optional>
#include <stdexcept>

#include "haylen/3d/animation/Clip3D.hpp"

namespace haylen::graphics3d {

void VideoTrack3D::apply(const animation::TrackClient::Sample& sample) {
    const gltf::GltfAnimationPointer3D pointer = parse(sample.target);
    const ModelRoot3D root{.tree = sample.tree, .node = sample.node};
    if (pointer.isBoolean()) {
        videos.setLooping(root, pointer.index, sample.value.x >= 0.5F);
    } else {
        videos.setPlayhead(root, pointer.index, sample.value.x);
    }
}

math::Vec4 VideoTrack3D::getRest(std::uint64_t tree, std::uint64_t node, std::string_view target) {
    const gltf::GltfAnimationPointer3D pointer = parse(target);
    const ModelRoot3D root{.tree = tree, .node = node};
    const float rest = pointer.isBoolean() ? (videos.isLooping(root, pointer.index) ? 1.0F : 0.0F) : static_cast<float>(videos.getPlayhead(root, pointer.index));
    return {rest, 0.0F, 0.0F, 0.0F};
}

gltf::GltfAnimationPointer3D VideoTrack3D::parse(std::string_view target) {
    const std::optional<gltf::GltfAnimationPointer3D> pointer = gltf::GltfAnimationPointer3D::parse(target);
    if (!pointer || pointer->object != gltf::GltfAnimationPointer3D::Object::Texture) {
        throw std::invalid_argument(std::format("A clip keys \"{}\" with the track \"{}\", which takes the pointer of the playhead or the loop of the video of a texture of a glTF file, such as \"/textures/0/extensions/KHR_texture_video/playhead\".", target, animation3d::Clip3D::kVideoTrack));
    }

    return *pointer;
}

} // namespace haylen::graphics3d
