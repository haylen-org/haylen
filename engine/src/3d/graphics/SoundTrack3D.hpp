#pragma once

#include <cstdint>
#include <string_view>

#include "3d/graphics/ModelVoices3D.hpp"
#include "haylen/3d/gltf/GltfAnimationPointer3D.hpp"
#include "haylen/animation/TrackProvider.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// The track `Clip3D::kSoundTrack` of the clips of glTF files, which changes a property of a source or of a node of an audio graph that a pointer of `KHR_animation_pointer` names in the copy that plays the clip.
class SoundTrack3D final : public animation::TrackProvider {
  public:
    explicit SoundTrack3D(ModelVoices3D& models) noexcept : voices(models) {}

    void apply(const animation::TrackClient::Sample& sample) override;
    [[nodiscard]] math::Vec4 getRest(std::uint64_t tree, std::uint64_t node, std::string_view target) override;

  private:
    [[nodiscard]] static gltf::GltfAnimationPointer3D parse(std::string_view target);

    ModelVoices3D& voices;
};

} // namespace haylen::graphics3d
