#pragma once

#include <cstdint>
#include <string_view>

#include "3d/graphics/ModelCopies3D.hpp"
#include "haylen/3d/gltf/AnimationPointer.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/animation/TrackProvider.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// The track `Clip3D::kMaterialTrack` of the clips of glTF files, which writes the value of a property of a material that a pointer of `KHR_animation_pointer` names into the material of the copy of the model that the animator plays on, a material of that copy alone, so every copy animates on its own, and the rest of each property is its value in the material of the file. The colors of glTF are linear and become the colors of a material, and a texture transform reaches the transform of the texture or of the map that reads that texture.
class MaterialTrack3D final : public animation::TrackProvider {
  public:
    explicit MaterialTrack3D(ModelCopies3D& models) noexcept : copies(models) {}

    void apply(const animation::TrackClient::Sample& sample) override;
    [[nodiscard]] math::Vec4 getRest(std::uint64_t node, std::string_view target) override;

  private:
    [[nodiscard]] static gltf::AnimationPointer parse(std::string_view target);
    [[nodiscard]] static math::Vec4 read(const Material3D::Options& options, const gltf::AnimationPointer& pointer);
    static void write(Material3D::Options& options, const gltf::AnimationPointer& pointer, math::Vec4 value);
    template <typename Options> [[nodiscard]] static auto& findTransform(Options& options, gltf::AnimationPointer::Texture texture);

    ModelCopies3D& copies;
};

} // namespace haylen::graphics3d
