#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "3d/graphics/ModelNodes3D.hpp"
#include "haylen/3d/gltf/GltfAnimationPointer3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

class ModelCopies3D;
struct ModelMedia3D;

// The cameras, the lights, the materials, the videos, the sounds and the environment of a glTF file as one copy of its model shows them, by their index in the file, which a behavior graph reads and changes. A camera and a light change on every node of the copy that holds them. A value that alone fits its property but not the others yet, such as a near plane past the far plane, is kept and shows once the others fit it.
class ModelParts3D final {
  public:
    // The nodes, the copies and what they play must outlive the parts.
    ModelParts3D(Model3D source, const ModelNodes3D& tree, const ModelInstancer3D::Types& kinds, ModelCopies3D& store, ModelMedia3D& playing);

    // The numbers of a property of a camera, a light, a material, the video of a texture or a sound, the first ones of a property of fewer than four.
    [[nodiscard]] math::Vec4 read(const gltf::GltfAnimationPointer3D& pointer) const;

    // Gives a property its numbers, which are finite, and returns `false` for numbers that it never takes, which leave it as it is.
    [[nodiscard]] bool write(const gltf::GltfAnimationPointer3D& pointer, math::Vec4 value);

    // The light of the profile that a node places by `EXT_lights_ies`.
    [[nodiscard]] const gltf::GltfNode3D::ProfileLight& getProfileLight(std::size_t node) const {
        return *profileLights.at(node);
    }
    [[nodiscard]] bool setProfileLight(std::size_t node, const gltf::GltfNode3D::ProfileLight& value);

    // The light of `EXT_lights_image_based` at an index of the file, of which the environment of the model shows the one of its scene.
    [[nodiscard]] const gltf::GltfImageLight3D& getImageLight(std::size_t light) const {
        return imageLights.at(light);
    }
    [[nodiscard]] bool setImageLight(std::size_t light, float intensity, math::Quat rotation);

  private:
    [[nodiscard]] static float& findCameraValue(gltf::GltfCamera3D& camera, gltf::GltfAnimationPointer3D::Property property);
    [[nodiscard]] static bool fits(const gltf::GltfCamera3D& camera, gltf::GltfAnimationPointer3D::Property property, float value) noexcept;
    [[nodiscard]] bool writeLight(gltf::GltfLight3D& light, const gltf::GltfAnimationPointer3D& pointer, math::Vec4 value) const;
    [[nodiscard]] bool writeVideo(const gltf::GltfAnimationPointer3D& pointer, float value) const;
    [[nodiscard]] bool writeMaterial(const gltf::GltfAnimationPointer3D& pointer, math::Vec4 value) const;
    void showCamera(std::size_t camera) const;
    void showLight(std::size_t light) const;

    Model3D model;
    const ModelNodes3D& nodes;
    ModelInstancer3D::Types types;
    ModelCopies3D& copies;
    ModelMedia3D& media;
    std::vector<gltf::GltfCamera3D> cameras;
    std::vector<gltf::GltfLight3D> lights;
    std::vector<gltf::GltfImageLight3D> imageLights;
    std::vector<std::optional<gltf::GltfNode3D::ProfileLight>> profileLights;
};

} // namespace haylen::graphics3d
