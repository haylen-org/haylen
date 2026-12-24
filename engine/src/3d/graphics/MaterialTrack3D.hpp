#pragma once

#include <cstdint>
#include <string_view>

#include "3d/graphics/ModelCopies3D.hpp"
#include "haylen/3d/gltf/GltfAnimationPointer3D.hpp"
#include "haylen/animation/TrackProvider.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// The track `Clip3D::kMaterialTrack` of the clips of glTF files, which writes the value of a property of a material that a pointer of `KHR_animation_pointer` names into the material of the copy of the model that the animator plays on, a material of that copy alone, so every copy animates on its own, and the rest of each property is its value in the material of the file. `MaterialPointer3D` reads and writes the values.
class MaterialTrack3D final : public animation::TrackProvider {
  public:
    explicit MaterialTrack3D(ModelCopies3D& models) noexcept : copies(models) {}

    void apply(const animation::TrackClient::Sample& sample) override;
    [[nodiscard]] math::Vec4 getRest(std::uint64_t tree, std::uint64_t node, std::string_view target) override;

  private:
    [[nodiscard]] static gltf::GltfAnimationPointer3D parse(std::string_view target);

    ModelCopies3D& copies;
};

} // namespace haylen::graphics3d
