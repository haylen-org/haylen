#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/gltf/GltfMesh3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::gltf {

// A place in the hierarchy of a scene, with its transform relative to its parent and what it holds: a mesh, with the skin that bends it and the copies of `EXT_mesh_gpu_instancing`, a camera, a light of `KHR_lights_punctual`, a light of `EXT_lights_ies`, an emitter of `KHR_audio_emitter`, the baked light around it and its children. A node gives its transform either as a matrix or as translation, rotation and scale, and the reader fills both forms, decomposing a matrix.
struct GltfNode3D {
    // The point light of a light profile of `EXT_lights_ies` that a node places, shining along the negative `z` axis of the node: the profile of the document, the factor of its candela values and its linear color.
    struct ProfileLight {
        std::size_t profile = 0;
        float multiplier = 1.0F;
        math::Vec3 color{1.0F, 1.0F, 1.0F};
    };

    // The most probes that a grid holds along an axis in a file, and the harmonics of the light of each.
    static constexpr std::uint32_t kMaxProbesAlongAxis = 64;
    static constexpr std::uint64_t kProbeHarmonics = 9;

    // The baked light probes of `HAYLEN_light_probes`, which stand in a grid over a box around the node: the size of the box and the probes along its axes, those of the node, the distance in meters past the box over which their light fades out, and the accessors of their light. The probes follow one another along `x`, then along `z` and then along `y`, with nine harmonics of radiance for each, and the weights say how much each counts, absent where all count in full.
    struct LightProbes {
        math::Vec3 size{};
        std::array<std::uint32_t, 3> counts{};
        float blendDistance = 1.0F;
        std::size_t harmonics = 0;
        std::optional<std::size_t> weights{};
    };

    // The baked reflections of `HAYLEN_reflection_probe` of a box around the node: the size of the box and the place of the eye from its middle, along the axes of the node, the distance in meters past the box over which they fade out, and the six square images that the eye sees along those axes, in the order `+x`, `-x`, `+y`, `-y`, `+z` and `-z`, whose light the intensity scales.
    struct ReflectionProbe {
        math::Vec3 size{};
        math::Vec3 captureOffset{};
        float blendDistance = 0.5F;
        int resolution = 0;
        std::array<std::size_t, 6> faces{};
        float intensity = 1.0F;
    };

    std::string name;
    std::vector<std::size_t> children;

    // The one node whose children list this node, which the reader finds.
    std::optional<std::size_t> parent;
    std::optional<std::size_t> camera;
    std::optional<std::size_t> light;
    std::optional<ProfileLight> profileLight;
    std::optional<std::size_t> audioEmitter;
    std::optional<std::size_t> mesh;
    std::optional<std::size_t> skin;

    // The matrix as the file gives it, which animations never target.
    std::optional<math::Mat4> matrix;
    math::Vec3 translation{0.0F, 0.0F, 0.0F};
    math::Quat rotation;
    math::Vec3 scale{1.0F, 1.0F, 1.0F};

    // The morph weights that replace the default weights of the mesh, empty when the node keeps them.
    std::vector<float> weights;

    // The attributes of the copies of the mesh of the node that `EXT_mesh_gpu_instancing` gives, sorted by name: `TRANSLATION`, `ROTATION` and `SCALE`, which place each copy in the space of the node, and the attributes of the app, which start with an underscore. Every accessor holds one element for each copy, and the list is empty for a node without copies.
    std::vector<GltfMesh3D::Attribute> instanceAttributes;

    // The place of the mesh of the node in the texture of its baked light, as `HAYLEN_lightmap` gives it: the offset and the scale of the coordinates that the texture is read at. The copies of a node hold theirs in the instance attribute `kLightMapPlaces`, where a scale of 0 leaves a copy without baked light.
    static constexpr std::string_view kLightMapPlaces = "_HAYLEN_LIGHTMAP";
    std::optional<math::Vec4> lightMapPlace;

    // The channel of the shadow mask textures of `HAYLEN_lightmap` that holds the baked shadows of the light of the node, from 0 to 3, or none for a light without them.
    static constexpr std::size_t kShadowMaskChannels = 4;
    std::optional<std::size_t> shadowMask;
    std::optional<LightProbes> lightProbes;
    std::optional<ReflectionProbe> reflectionProbe;

    // The nodes of the lower levels of detail of `MSFT_lod`, each simpler than the one before it, and the shares of the screen of `MSFT_screencoverage` in its extras: the share below which each level but the lowest gives way to the next, from this node, and one more below which the lowest gives way to nothing. Both are empty without the extension, and the shares without the extras or where their count or order gives no level a place.
    std::vector<std::size_t> lods;
    std::vector<float> lodCoverages;

    // How far the surface of each lower level lies from that of the mesh, as a share of the diameter of the sphere of the mesh, as `HAYLEN_lod_errors` gives it, one above 0 for each level, or empty for levels that change by their shares of the screen.
    std::vector<float> lodErrors;

    // Whether the node and its descendants show, as `KHR_node_visibility` gives it, and whether a person may select it and hover over it, as `KHR_node_selectability` and `KHR_node_hoverability` give them, each true without its extension.
    bool visible = true;
    bool selectable = true;
    bool hoverable = true;
    core::Json extras;
    core::Json extensions;

    // The transform relative to the parent: the matrix of the file, or the composition of translation, rotation and scale.
    [[nodiscard]] math::Mat4 getLocalMatrix() const noexcept;

    // The accessor of an attribute of the copies, or nothing when the node lacks it.
    [[nodiscard]] std::optional<std::size_t> findInstanceAttribute(std::string_view attribute) const noexcept;
};

} // namespace haylen::gltf
