#pragma once

#include <cstdint>
#include <string_view>

#include "3d/graphics/ModelVideos3D.hpp"
#include "haylen/3d/gltf/GltfAnimationPointer3D.hpp"
#include "haylen/animation/TrackProvider.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// The track `Clip3D::kVideoTrack` of the clips of glTF files, which moves the playhead or sets the loop of the video of a texture that a pointer of `KHR_animation_pointer` names. The copies of a model share its videos, so the copy that plays the clip first leads the others, and the rest of a playhead is the time that the video shows as the clip starts.
class VideoTrack3D final : public animation::TrackProvider {
  public:
    explicit VideoTrack3D(ModelVideos3D& models) noexcept : videos(models) {}

    void apply(const animation::TrackClient::Sample& sample) override;
    [[nodiscard]] math::Vec4 getRest(std::uint64_t tree, std::uint64_t node, std::string_view target) override;

  private:
    [[nodiscard]] static gltf::GltfAnimationPointer3D parse(std::string_view target);

    ModelVideos3D& videos;
};

} // namespace haylen::graphics3d
