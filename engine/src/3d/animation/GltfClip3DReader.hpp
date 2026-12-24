#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "3d/gltf/PointerRange3D.hpp"
#include "haylen/3d/animation/Clip3D.hpp"
#include "haylen/3d/gltf/GltfAnimationPointer3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/gltf/GltfReadError3D.hpp"

namespace haylen::animation3d {

// Makes the clip of an animation of a glTF document: a track for each channel that targets a node, and for each pointer of `KHR_animation_pointer` the tracks of what it animates, with the times and values of its sampler as the accessor reader gives them. It checks what it reads again, since a document can come from code as well as from the reader, and refuses what does not make a clip with the `gltf::GltfReadError3D` of the file, which names the file and the animation.
class GltfClip3DReader final {
  public:
    [[nodiscard]] static Clip3D read(const gltf::GltfDocument3D& file, std::size_t index);

    // Whether the clip keys what a channel animates, as `Clip3D::keysGltfChannel` tells.
    [[nodiscard]] static bool keys(const gltf::GltfAnimation3D::Channel& channel);

  private:
    // What one track of a channel keys: its target and property, the type of its keys and of the values of the file, how many morph targets each key weighs, how the values of the file become those of the track, the values of the file that the property takes, where it takes no other, and whether another track of the channel told of its keys already.
    struct Binding {
        std::string target;
        std::string property;
        Track3D::Type type = Track3D::Type::Number;
        gltf::GltfAccessor3D::Type expected = gltf::GltfAccessor3D::Type::Scalar;
        std::size_t morphTargets = 0;
        float scale = 1.0F;
        std::optional<gltf::PointerRange3D> range{};
        bool reported = false;
    };

    GltfClip3DReader(const gltf::GltfDocument3D& file, std::size_t index);

    [[nodiscard]] Clip3D read();
    void addChannel(std::size_t channel);
    void addPointer(std::size_t channel, const gltf::GltfAnimationPointer3D& pointer);
    void addMeshWeights(std::size_t channel, std::size_t mesh);
    void addParts(std::size_t channel, const gltf::GltfAnimationPointer3D& pointer, const std::string& property, Track3D::Type type, float scale);
    [[nodiscard]] Track3D readChannel(std::size_t channel, const Binding& binding) const;

    // Says once for a channel that a key lies outside the values that its property takes.
    void reportKeys(std::size_t channel, std::span<const float> values, animation::Interpolation interpolation, const Binding& binding) const;
    [[nodiscard]] std::size_t getMorphTargets(std::size_t channel, std::size_t node) const;
    [[nodiscard]] static std::vector<float> addAlpha(const std::vector<float>& values, bool cubicSpline);
    [[noreturn]] void fail(gltf::GltfReadError3D::Problem problem, const std::string& reason) const;

    const gltf::GltfDocument3D& document;
    std::size_t animation = 0;
    const gltf::GltfAnimation3D& source;
    std::vector<std::string> names;
    std::vector<bool> keyedWeights;
    std::vector<Track3D> tracks;
};

} // namespace haylen::animation3d
