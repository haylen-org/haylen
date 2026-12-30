#pragma once

#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/io/PackageReader.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::gltf {

// The metallic-roughness material of glTF. Factors are linear, the base color and emissive textures are sRGB and the others linear. A default material is the material of the specification that a primitive without a material draws with.
struct GltfMaterial3D {
    // How the alpha of the base color covers what lies behind: not at all, by the cutoff, or by blending.
    enum class AlphaMode : std::uint8_t {
        Opaque,
        Mask,
        Blend,
    };

    // The texture transform of `KHR_texture_transform`, which scales the texture coordinates, turns them by the rotation in radians and moves them by the offset, and may read another set of texture coordinates.
    struct TextureTransform {
        math::Vec2 offset{};
        float rotation = 0.0F;
        math::Vec2 scale{1.0F, 1.0F};
        std::optional<std::uint32_t> texCoord;
    };

    // A texture that a material reads, with the set of texture coordinates it reads at, `TEXCOORD_<texCoord>` of the primitive, and its texture transform.
    struct TextureInfo {
        std::size_t index = 0;
        std::uint32_t texCoord = 0;
        std::optional<TextureTransform> transform{};
        core::Json extras{};
        core::Json extensions{};
    };

    // The clear coat of `KHR_materials_clearcoat`: its share in the red channel of its texture, its roughness in the green channel of its roughness texture, and its normal texture with its scale.
    struct Clearcoat {
        float factor = 0.0F;
        std::optional<TextureInfo> texture;
        float roughnessFactor = 0.0F;
        std::optional<TextureInfo> roughnessTexture;
        std::optional<TextureInfo> normalTexture;
        float normalScale = 1.0F;
    };

    // The specular layer of `KHR_materials_specular`: its strength in the alpha channel of its texture and its linear color in the colors of its color texture, which is sRGB.
    struct Specular {
        float factor = 1.0F;
        std::optional<TextureInfo> texture;
        math::Vec3 colorFactor{1.0F, 1.0F, 1.0F};
        std::optional<TextureInfo> colorTexture;
    };

    // The sheen of `KHR_materials_sheen`: its linear color in the colors of its color texture, which is sRGB, and its roughness in the alpha channel of its roughness texture.
    struct Sheen {
        math::Vec3 colorFactor{0.0F, 0.0F, 0.0F};
        std::optional<TextureInfo> colorTexture;
        float roughnessFactor = 0.0F;
        std::optional<TextureInfo> roughnessTexture;
    };

    // The thin film of `KHR_materials_iridescence`: its share in the red channel of its texture, its index of refraction, and its thickness in nanometers from the minimum to the maximum by the green channel of its thickness texture.
    struct Iridescence {
        float factor = 0.0F;
        std::optional<TextureInfo> texture;
        float ior = 1.3F;
        float thicknessMinimum = 100.0F;
        float thicknessMaximum = 400.0F;
        std::optional<TextureInfo> thicknessTexture;
    };

    // The stretched highlight of `KHR_materials_anisotropy`: its strength, the turn in radians of its direction from the tangent, and its texture, whose red and green channels hold the direction and blue channel the strength.
    struct Anisotropy {
        float strength = 0.0F;
        float rotation = 0.0F;
        std::optional<TextureInfo> texture;
    };

    // The diffuse transmission of `KHR_materials_diffuse_transmission`: its share in the alpha channel of its texture and its linear color in the colors of its color texture, which is sRGB.
    struct DiffuseTransmission {
        float factor = 0.0F;
        std::optional<TextureInfo> texture;
        math::Vec3 colorFactor{1.0F, 1.0F, 1.0F};
        std::optional<TextureInfo> colorTexture;
    };

    // The scatter of `KHR_materials_scatter` in its draft, which turns a share of the transmission of the surface into diffuse light: its strength in the alpha channel of its texture, the linear multi-scatter color in the colors of its color texture, which is sRGB, and its anisotropy between -1 and 1 without either end, which sends the scattered light back toward the light at -1 and through the surface at 1.
    struct Scatter {
        float strengthFactor = 0.0F;
        std::optional<TextureInfo> strengthTexture;
        math::Vec3 multiscatterColorFactor{1.0F, 1.0F, 1.0F};
        std::optional<TextureInfo> multiscatterColorTexture;
        float anisotropy = 0.0F;
    };

    // The retroreflection of `KHR_materials_retroreflection`, which sends the reflection of the base back toward the eye, as road signs and safety vests do: its share from the reflection of a mirror at 0 to the reflection back at 1, in the red channel of its texture.
    struct Retroreflection {
        float factor = 0.0F;
        std::optional<TextureInfo> texture;
    };

    // The light that passes through a surface of `KHR_materials_transmission`: its share in the red channel of its texture.
    struct Transmission {
        float factor = 0.0F;
        std::optional<TextureInfo> texture;
    };

    // The volume behind a surface of `KHR_materials_volume`: its thickness in meters along the scale of the node, in the green channel of its texture, and the linear color that the light takes after the attenuation distance in meters, which is infinite without one.
    struct Volume {
        float thicknessFactor = 0.0F;
        std::optional<TextureInfo> thicknessTexture{};
        float attenuationDistance = std::numeric_limits<float>::infinity();
        math::Vec3 attenuationColor{1.0F, 1.0F, 1.0F};
    };

    // The impostor of `HAYLEN_impostor`, which `haylen app bake impostors` writes: a material that shows a model from every side on one flat mesh through the views of its textures, which hold as many views along each side as `views`, taken over the whole sphere around the model or over its upper half. The center and the radius in meters of the sphere around the model lie in the space of the mesh, and the texture holds the normal of each point in that space in its colors and in its alpha how far the point stands toward the view, from the back of the sphere at 0 to its front at 1.
    struct Impostor {
        static constexpr std::uint32_t kMinViews = 2;
        static constexpr std::uint32_t kMaxViews = 64;

        std::uint32_t views = kMinViews;
        bool hemisphere = false;
        math::Vec3 center{0.0F, 0.0F, 0.0F};
        float radius = 1.0F;
        TextureInfo normalDepthTexture{};
    };

    // The baked light of `HAYLEN_lightmap`, which `haylen app bake lightmaps` writes: the texture of the light that reaches the surface, as RGBM, whose colors times the fourth power of its alpha times the range give the illuminance. The nodes hold the place of each copy of a mesh in the texture. The direction texture holds the mean direction of that light and the shadow mask texture the shares of the mixed lights that their baked shadows leave, each at the same place, or none, and the light blends its texels by a cubic curve when it is bicubic.
    struct LightMap {
        TextureInfo texture{};
        float range = 1.0F;
        std::optional<TextureInfo> directionTexture{};
        std::optional<TextureInfo> shadowMaskTexture{};
        bool bicubic = false;
    };

    // The surface shader of `HAYLEN_material_shader`, which the build of an app compiles from the procedural graphs of the material: the package in a file beside the document, its reader once the reader of the document loaded it, and the textures that the shader reads by the names of its parameters. The slots of the material keep what the file gave them, for a program without the extension.
    struct Shader {
        // The ends of the names of the two parameters beside a texture, the rows of its transform, whose first ends with 1 for a texture whose texels still hold the curve of sRGB and with 0 for any other.
        static constexpr std::string_view kAcross = "_across";
        static constexpr std::string_view kDown = "_down";

        // A texture and whether it holds colors, which are sRGB, or plain values.
        struct Texture {
            std::string name{};
            bool isColor = false;
            TextureInfo info{};
        };

        // The URI as the file writes it and the path of the package in the content folder.
        std::string uri{};
        std::string path{};
        std::shared_ptr<io::PackageReader> package{};
        std::vector<Texture> textures{};
    };

    std::string name;
    math::Vec4 baseColorFactor{1.0F, 1.0F, 1.0F, 1.0F};
    std::optional<TextureInfo> baseColorTexture;
    float metallicFactor = 1.0F;
    float roughnessFactor = 1.0F;

    // Roughness in the green channel and metalness in the blue channel.
    std::optional<TextureInfo> metallicRoughnessTexture;
    std::optional<TextureInfo> normalTexture;
    float normalScale = 1.0F;

    // Occlusion in the red channel, which `occlusionStrength` blends in.
    std::optional<TextureInfo> occlusionTexture;
    float occlusionStrength = 1.0F;
    std::optional<TextureInfo> emissiveTexture;
    math::Vec3 emissiveFactor{0.0F, 0.0F, 0.0F};
    AlphaMode alphaMode = AlphaMode::Opaque;

    // The alpha under which a masked material draws nothing, which only the mode `Mask` uses. A cutoff above 1 hides the whole surface.
    float alphaCutoff = 0.5F;
    bool doubleSided = false;

    // The layers of the extensions of materials that the reader knows, each set only for a material that has its extension, and the dispersion of `KHR_materials_dispersion`, 20 over the Abbe number of the volume.
    std::optional<Clearcoat> clearcoat;
    std::optional<Specular> specular;
    std::optional<Sheen> sheen;
    std::optional<Iridescence> iridescence;
    std::optional<Anisotropy> anisotropy;
    std::optional<DiffuseTransmission> diffuseTransmission;
    std::optional<Scatter> scatter;
    std::optional<Retroreflection> retroreflection;
    std::optional<float> dispersion;

    // The strength that multiplies the emission of `KHR_materials_emissive_strength`, the index of refraction of `KHR_materials_ior`, where 0 stands for a surface that reflects its whole specular color from every side, the transmission and the volume, the views of an impostor, the baked light, the surface shader of its graphs, and whether the surface shows its base color without light by `KHR_materials_unlit`.
    std::optional<float> emissiveStrength;
    std::optional<float> ior;
    std::optional<Transmission> transmission;
    std::optional<Volume> volume;
    std::optional<Impostor> impostor;
    std::optional<LightMap> lightMap;
    std::optional<Shader> shader;
    bool unlit = false;

    // The materials of the lower levels of detail of `MSFT_lod`, each simpler than the one before it, which the levels of detail of a node take, or none.
    std::vector<std::size_t> lods;

    // The extras and extensions of the part `pbrMetallicRoughness`, apart from those of the material.
    core::Json pbrExtras;
    core::Json pbrExtensions;
    core::Json extras;
    core::Json extensions;
};

} // namespace haylen::gltf

namespace haylen::core {

template <> struct EnumNames<haylen::gltf::GltfMaterial3D::AlphaMode> : EnumTable<haylen::gltf::GltfMaterial3D::AlphaMode> {
    static constexpr std::array<Entry, 3> kNames{{{"opaque", Value::Opaque}, {"mask", Value::Mask}, {"blend", Value::Blend}}};
};

} // namespace haylen::core
