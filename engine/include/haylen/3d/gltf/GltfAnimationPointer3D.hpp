#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include "haylen/3d/gltf/GltfAccessor3D.hpp"
#include "haylen/3d/gltf/GltfMaterial3D.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::gltf {

// A property of a glTF file that the pointer of a channel of `KHR_animation_pointer` names, as the reader knows it: a property of a node, of a mesh, of a camera, of a light of `KHR_lights_punctual`, of the video of a texture of `KHR_texture_video`, of a node or a source of `KHR_audio_graph` or of a material with its layers and its texture transforms, such as `/materials/2/pbrMetallicRoughness/baseColorFactor`.
struct GltfAnimationPointer3D {
    // The kind of object whose property the pointer names.
    enum class Object : std::uint8_t {
        Node,
        Mesh,
        Camera,
        Light,
        Material,
        Texture,
        AudioNode,
        AudioSource,
    };

    // The property, named after its key in the file, with its layer before it where two layers share a key.
    enum class Property : std::uint8_t {
        Translation,
        Rotation,
        Scale,
        Weights,
        Visible,
        Selectable,
        Hoverable,
        OrthographicXmag,
        OrthographicYmag,
        OrthographicZnear,
        OrthographicZfar,
        PerspectiveAspectRatio,
        PerspectiveYfov,
        PerspectiveZnear,
        PerspectiveZfar,
        Color,
        Intensity,
        Range,
        SpotInnerConeAngle,
        SpotOuterConeAngle,
        BaseColorFactor,
        MetallicFactor,
        RoughnessFactor,
        AlphaCutoff,
        EmissiveFactor,
        NormalScale,
        OcclusionStrength,
        EmissiveStrength,
        Ior,
        Dispersion,
        TransmissionFactor,
        ThicknessFactor,
        AttenuationDistance,
        AttenuationColor,
        ClearcoatFactor,
        ClearcoatRoughnessFactor,
        ClearcoatNormalScale,
        SpecularFactor,
        SpecularColorFactor,
        SheenColorFactor,
        SheenRoughnessFactor,
        IridescenceFactor,
        IridescenceIor,
        IridescenceThicknessMinimum,
        IridescenceThicknessMaximum,
        AnisotropyStrength,
        AnisotropyRotation,
        DiffuseTransmissionFactor,
        DiffuseTransmissionColorFactor,
        ScatterStrengthFactor,
        MultiscatterColorFactor,
        ScatterAnisotropy,
        RetroreflectionFactor,
        TextureOffset,
        TextureRotation,
        TextureScale,
        VideoPlayhead,
        VideoLoop,
        AudioGain,
        AudioDelayTime,
        AudioFrequency,
        AudioQualityFactor,
        AudioDetune,
        AudioBypass,
        AudioLoopStart,
        AudioLoopEnd,
        AudioOffset,
        AudioWhen,
        AudioDuration,
        AudioPlaybackRate,
    };

    // The texture of a material whose `KHR_texture_transform` a pointer names, or none.
    enum class Texture : std::uint8_t {
        None,
        BaseColor,
        MetallicRoughness,
        Normal,
        Occlusion,
        Emissive,
        Clearcoat,
        ClearcoatRoughness,
        ClearcoatNormal,
        Specular,
        SpecularColor,
        SheenColor,
        SheenRoughness,
        Iridescence,
        IridescenceThickness,
        Anisotropy,
        DiffuseTransmission,
        DiffuseTransmissionColor,
        ScatterStrength,
        MultiscatterColor,
        Transmission,
        Thickness,
        Retroreflection,
    };

    Object object = Object::Node;
    std::size_t index = 0;
    Property property = Property::Translation;
    Texture texture = Texture::None;

    // The audio graph of the node, for a pointer that names a property of a node of one.
    std::size_t graph = 0;

    // The property that a pointer names, or none for a pointer that names a property the reader does not know, such as one of an extension of another vendor.
    [[nodiscard]] static std::optional<GltfAnimationPointer3D> parse(std::string_view pointer);

    // The type of the elements of the values that a channel gives the property: `Scalar` for a number, a boolean or the morph weights, whose channel gives one number for each morph target.
    [[nodiscard]] GltfAccessor3D::Type getType() const noexcept;

    // Whether the property holds a boolean, which the values give as unsigned bytes that are true unless they are 0.
    [[nodiscard]] bool isBoolean() const noexcept;

    // Whether a material of a file holds the property of a material that the pointer names, which a property of a layer needs the extension of the layer for and a texture transform the transform of its texture.
    [[nodiscard]] bool isHeldBy(const GltfMaterial3D& material) const noexcept;

    // Gives a material the layer or the texture transform that holds the property, at values that change nothing, so a channel may animate it. It never makes a texture, so a property of a texture that the material lacks stays without a holder.
    void hold(GltfMaterial3D& material) const;

    // The texture that a material reads for a slot, or null for a slot without one.
    [[nodiscard]] static const GltfMaterial3D::TextureInfo* getTexture(const GltfMaterial3D& material, Texture slot) noexcept;

  private:
    // The index of an object at the start of `rest`, written without leading zeros and followed by a slash, which leaves `rest` after the slash.
    [[nodiscard]] static std::optional<std::size_t> readIndex(std::string_view& rest) noexcept;
    [[nodiscard]] static std::optional<GltfAnimationPointer3D> parseMaterial(std::size_t index, std::string_view path) noexcept;

    // The texture of a slot of a material, which is const as the material is, or null for a slot of a layer that the material lacks.
    template <typename Held> [[nodiscard]] static auto findTexture(Held& material, Texture slot) noexcept -> decltype(&material.baseColorTexture);
};

} // namespace haylen::gltf

namespace haylen::core {

template <> struct EnumNames<haylen::gltf::GltfAnimationPointer3D::Object> : EnumTable<haylen::gltf::GltfAnimationPointer3D::Object> {
    static constexpr std::array<Entry, 8> kNames{{{"node", Value::Node}, {"mesh", Value::Mesh}, {"camera", Value::Camera}, {"light", Value::Light}, {"material", Value::Material}, {"texture", Value::Texture}, {"audioNode", Value::AudioNode}, {"audioSource", Value::AudioSource}}};
};

template <> struct EnumNames<haylen::gltf::GltfAnimationPointer3D::Property> : EnumTable<haylen::gltf::GltfAnimationPointer3D::Property> {
    static constexpr std::array<Entry, 70> kNames{{
        {"translation", Value::Translation}, {"rotation", Value::Rotation}, {"scale", Value::Scale}, {"weights", Value::Weights}, {"visible", Value::Visible}, {"selectable", Value::Selectable}, {"hoverable", Value::Hoverable}, {"orthographicXmag", Value::OrthographicXmag}, {"orthographicYmag", Value::OrthographicYmag}, {"orthographicZnear", Value::OrthographicZnear}, {"orthographicZfar", Value::OrthographicZfar}, {"perspectiveAspectRatio", Value::PerspectiveAspectRatio}, {"perspectiveYfov", Value::PerspectiveYfov}, {"perspectiveZnear", Value::PerspectiveZnear}, {"perspectiveZfar", Value::PerspectiveZfar}, {"color", Value::Color}, {"intensity", Value::Intensity}, {"range", Value::Range}, {"spotInnerConeAngle", Value::SpotInnerConeAngle}, {"spotOuterConeAngle", Value::SpotOuterConeAngle}, {"baseColorFactor", Value::BaseColorFactor}, {"metallicFactor", Value::MetallicFactor}, {"roughnessFactor", Value::RoughnessFactor}, {"alphaCutoff", Value::AlphaCutoff}, {"emissiveFactor", Value::EmissiveFactor}, {"normalScale", Value::NormalScale}, {"occlusionStrength", Value::OcclusionStrength}, {"emissiveStrength", Value::EmissiveStrength}, {"ior", Value::Ior}, {"dispersion", Value::Dispersion}, {"transmissionFactor", Value::TransmissionFactor}, {"thicknessFactor", Value::ThicknessFactor}, {"attenuationDistance", Value::AttenuationDistance}, {"attenuationColor", Value::AttenuationColor}, {"clearcoatFactor", Value::ClearcoatFactor}, {"clearcoatRoughnessFactor", Value::ClearcoatRoughnessFactor}, {"clearcoatNormalScale", Value::ClearcoatNormalScale}, {"specularFactor", Value::SpecularFactor}, {"specularColorFactor", Value::SpecularColorFactor}, {"sheenColorFactor", Value::SheenColorFactor}, {"sheenRoughnessFactor", Value::SheenRoughnessFactor}, {"iridescenceFactor", Value::IridescenceFactor}, {"iridescenceIor", Value::IridescenceIor}, {"iridescenceThicknessMinimum", Value::IridescenceThicknessMinimum}, {"iridescenceThicknessMaximum", Value::IridescenceThicknessMaximum}, {"anisotropyStrength", Value::AnisotropyStrength}, {"anisotropyRotation", Value::AnisotropyRotation}, {"diffuseTransmissionFactor", Value::DiffuseTransmissionFactor}, {"diffuseTransmissionColorFactor", Value::DiffuseTransmissionColorFactor}, {"scatterStrengthFactor", Value::ScatterStrengthFactor}, {"multiscatterColorFactor", Value::MultiscatterColorFactor}, {"scatterAnisotropy", Value::ScatterAnisotropy}, {"retroreflectionFactor", Value::RetroreflectionFactor}, {"textureOffset", Value::TextureOffset}, {"textureRotation", Value::TextureRotation}, {"textureScale", Value::TextureScale}, {"videoPlayhead", Value::VideoPlayhead}, {"videoLoop", Value::VideoLoop}, {"audioGain", Value::AudioGain}, {"audioDelayTime", Value::AudioDelayTime}, {"audioFrequency", Value::AudioFrequency}, {"audioQualityFactor", Value::AudioQualityFactor}, {"audioDetune", Value::AudioDetune}, {"audioBypass", Value::AudioBypass}, {"audioLoopStart", Value::AudioLoopStart}, {"audioLoopEnd", Value::AudioLoopEnd}, {"audioOffset", Value::AudioOffset}, {"audioWhen", Value::AudioWhen}, {"audioDuration", Value::AudioDuration}, {"audioPlaybackRate", Value::AudioPlaybackRate},
    }};
};

template <> struct EnumNames<haylen::gltf::GltfAnimationPointer3D::Texture> : EnumTable<haylen::gltf::GltfAnimationPointer3D::Texture> {
    static constexpr std::array<Entry, 23> kNames{{
        {"none", Value::None}, {"baseColor", Value::BaseColor}, {"metallicRoughness", Value::MetallicRoughness}, {"normal", Value::Normal}, {"occlusion", Value::Occlusion}, {"emissive", Value::Emissive}, {"clearcoat", Value::Clearcoat}, {"clearcoatRoughness", Value::ClearcoatRoughness}, {"clearcoatNormal", Value::ClearcoatNormal}, {"specular", Value::Specular}, {"specularColor", Value::SpecularColor}, {"sheenColor", Value::SheenColor}, {"sheenRoughness", Value::SheenRoughness}, {"iridescence", Value::Iridescence}, {"iridescenceThickness", Value::IridescenceThickness}, {"anisotropy", Value::Anisotropy}, {"diffuseTransmission", Value::DiffuseTransmission}, {"diffuseTransmissionColor", Value::DiffuseTransmissionColor}, {"scatterStrength", Value::ScatterStrength}, {"multiscatterColor", Value::MultiscatterColor}, {"transmission", Value::Transmission}, {"thickness", Value::Thickness}, {"retroreflection", Value::Retroreflection},
    }};
};

} // namespace haylen::core
