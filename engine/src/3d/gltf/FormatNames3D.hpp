#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/3d/gltf/GltfAccessor3D.hpp"
#include "haylen/3d/gltf/GltfAnimation3D.hpp"
#include "haylen/3d/gltf/GltfAnimationPointer3D.hpp"
#include "haylen/3d/gltf/GltfBufferView3D.hpp"
#include "haylen/3d/gltf/GltfCamera3D.hpp"
#include "haylen/3d/gltf/GltfLight3D.hpp"
#include "haylen/3d/gltf/GltfMaterial3D.hpp"
#include "haylen/3d/gltf/GltfMesh3D.hpp"
#include "haylen/3d/gltf/GltfSampler3D.hpp"
#include "haylen/animation/Interpolation.hpp"
#include "haylen/audio/SoundGraph.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::gltf {

// The values that the glTF format writes for its enums, the numbers of the graphics API it grew from and its own strings, and the bounds that the validation of the data takes from the official validator of glTF.
class FormatNames3D final {
  public:
    // How far a unit vector or a unit quaternion may be from a length of one, slightly more than the error that quantizing to signed bytes leaves.
    static constexpr double kUnitLengthThresholdVec3 = 0.00674;
    static constexpr double kUnitLengthThresholdVec4 = 0.00769;

    // The types of accessors, such as `VEC3`.
    class AccessorTypes final : public core::EnumTable<GltfAccessor3D::Type, AccessorTypes> {
      public:
        static constexpr std::array<Entry, 7> kNames{{{"SCALAR", Value::Scalar}, {"VEC2", Value::Vec2}, {"VEC3", Value::Vec3}, {"VEC4", Value::Vec4}, {"MAT2", Value::Mat2}, {"MAT3", Value::Mat3}, {"MAT4", Value::Mat4}}};
    };

    // The alpha modes of materials, such as `MASK`.
    class AlphaModes final : public core::EnumTable<GltfMaterial3D::AlphaMode, AlphaModes> {
      public:
        static constexpr std::array<Entry, 3> kNames{{{"OPAQUE", Value::Opaque}, {"MASK", Value::Mask}, {"BLEND", Value::Blend}}};
    };

    // The types of cameras.
    class CameraTypes final : public core::EnumTable<GltfCamera3D::Type, CameraTypes> {
      public:
        static constexpr std::array<Entry, 2> kNames{{{"perspective", Value::Perspective}, {"orthographic", Value::Orthographic}}};
    };

    // The types of the lights of `KHR_lights_punctual`.
    class LightTypes final : public core::EnumTable<GltfLight3D::Type, LightTypes> {
      public:
        static constexpr std::array<Entry, 3> kNames{{{"directional", Value::Directional}, {"point", Value::Point}, {"spot", Value::Spot}}};
    };

    // The modes of the compressed streams of buffer views, such as `TRIANGLES`.
    class CompressionModes final : public core::EnumTable<GltfBufferView3D::Compression::Mode, CompressionModes> {
      public:
        static constexpr std::array<Entry, 3> kNames{{{"ATTRIBUTES", Value::Attributes}, {"TRIANGLES", Value::Triangles}, {"INDICES", Value::Indices}}};
    };

    // The color spaces of the splats of `KHR_gaussian_splatting`.
    class SplatColorSpaces final : public core::EnumTable<GltfMesh3D::Primitive::GaussianSplatting::ColorSpace, SplatColorSpaces> {
      public:
        static constexpr std::array<Entry, 2> kNames{{{"srgb_rec709_display", Value::SrgbRec709Display}, {"lin_rec709_display", Value::LinRec709Display}}};
    };

    // The filters of the compressed streams of buffer views, such as `OCTAHEDRAL`.
    class CompressionFilters final : public core::EnumTable<GltfBufferView3D::Compression::Filter, CompressionFilters> {
      public:
        static constexpr std::array<Entry, 5> kNames{{{"NONE", Value::None}, {"OCTAHEDRAL", Value::Octahedral}, {"QUATERNION", Value::Quaternion}, {"EXPONENTIAL", Value::Exponential}, {"COLOR", Value::Color}}};
    };

    // The interpolations of the samplers of animations, such as `CUBICSPLINE`.
    class Interpolations final : public core::EnumTable<animation::Interpolation, Interpolations> {
      public:
        static constexpr std::array<Entry, 3> kNames{{{"STEP", Value::Step}, {"LINEAR", Value::Linear}, {"CUBICSPLINE", Value::CubicSpline}}};
    };

    // The properties of nodes that the channels of animations move, and the path `pointer` of `KHR_animation_pointer`.
    class Paths final : public core::EnumTable<GltfAnimation3D::Path, Paths> {
      public:
        static constexpr std::array<Entry, 5> kNames{{{"translation", Value::Translation}, {"rotation", Value::Rotation}, {"scale", Value::Scale}, {"weights", Value::Weights}, {"pointer", Value::Pointer}}};
    };

    // The properties of nodes that the pointers of `KHR_animation_pointer` name after `/nodes/<index>/`.
    class PointerNodePaths final : public core::EnumTable<GltfAnimationPointer3D::Property, PointerNodePaths> {
      public:
        static constexpr std::array<Entry, 7> kNames{{{"translation", Value::Translation}, {"rotation", Value::Rotation}, {"scale", Value::Scale}, {"weights", Value::Weights}, {"extensions/KHR_node_visibility/visible", Value::Visible}, {"extensions/KHR_node_selectability/selectable", Value::Selectable}, {"extensions/KHR_node_hoverability/hoverable", Value::Hoverable}}};
    };

    // The properties of meshes that the pointers name after `/meshes/<index>/`.
    class PointerMeshPaths final : public core::EnumTable<GltfAnimationPointer3D::Property, PointerMeshPaths> {
      public:
        static constexpr std::array<Entry, 1> kNames{{{"weights", Value::Weights}}};
    };

    // The properties of cameras that the pointers name after `/cameras/<index>/`.
    class PointerCameraPaths final : public core::EnumTable<GltfAnimationPointer3D::Property, PointerCameraPaths> {
      public:
        static constexpr std::array<Entry, 8> kNames{{{"orthographic/xmag", Value::OrthographicXmag}, {"orthographic/ymag", Value::OrthographicYmag}, {"orthographic/znear", Value::OrthographicZnear}, {"orthographic/zfar", Value::OrthographicZfar}, {"perspective/aspectRatio", Value::PerspectiveAspectRatio}, {"perspective/yfov", Value::PerspectiveYfov}, {"perspective/znear", Value::PerspectiveZnear}, {"perspective/zfar", Value::PerspectiveZfar}}};
    };

    // The properties of the lights of `KHR_lights_punctual` that the pointers name after `/extensions/KHR_lights_punctual/lights/<index>/`.
    class PointerLightPaths final : public core::EnumTable<GltfAnimationPointer3D::Property, PointerLightPaths> {
      public:
        static constexpr std::array<Entry, 5> kNames{{{"color", Value::Color}, {"intensity", Value::Intensity}, {"range", Value::Range}, {"spot/innerConeAngle", Value::SpotInnerConeAngle}, {"spot/outerConeAngle", Value::SpotOuterConeAngle}}};
    };

    // The properties of materials and their layers that the pointers name after `/materials/<index>/`.
    class PointerMaterialPaths final : public core::EnumTable<GltfAnimationPointer3D::Property, PointerMaterialPaths> {
      public:
        static constexpr std::array<Entry, 33> kNames{{{"pbrMetallicRoughness/baseColorFactor", Value::BaseColorFactor}, {"pbrMetallicRoughness/metallicFactor", Value::MetallicFactor}, {"pbrMetallicRoughness/roughnessFactor", Value::RoughnessFactor}, {"alphaCutoff", Value::AlphaCutoff}, {"emissiveFactor", Value::EmissiveFactor}, {"normalTexture/scale", Value::NormalScale}, {"occlusionTexture/strength", Value::OcclusionStrength}, {"extensions/KHR_materials_emissive_strength/emissiveStrength", Value::EmissiveStrength}, {"extensions/KHR_materials_ior/ior", Value::Ior}, {"extensions/KHR_materials_dispersion/dispersion", Value::Dispersion}, {"extensions/KHR_materials_transmission/transmissionFactor", Value::TransmissionFactor}, {"extensions/KHR_materials_volume/thicknessFactor", Value::ThicknessFactor}, {"extensions/KHR_materials_volume/attenuationDistance", Value::AttenuationDistance}, {"extensions/KHR_materials_volume/attenuationColor", Value::AttenuationColor}, {"extensions/KHR_materials_clearcoat/clearcoatFactor", Value::ClearcoatFactor}, {"extensions/KHR_materials_clearcoat/clearcoatRoughnessFactor", Value::ClearcoatRoughnessFactor}, {"extensions/KHR_materials_clearcoat/clearcoatNormalTexture/scale", Value::ClearcoatNormalScale}, {"extensions/KHR_materials_specular/specularFactor", Value::SpecularFactor}, {"extensions/KHR_materials_specular/specularColorFactor", Value::SpecularColorFactor}, {"extensions/KHR_materials_sheen/sheenColorFactor", Value::SheenColorFactor}, {"extensions/KHR_materials_sheen/sheenRoughnessFactor", Value::SheenRoughnessFactor}, {"extensions/KHR_materials_iridescence/iridescenceFactor", Value::IridescenceFactor}, {"extensions/KHR_materials_iridescence/iridescenceIor", Value::IridescenceIor}, {"extensions/KHR_materials_iridescence/iridescenceThicknessMinimum", Value::IridescenceThicknessMinimum}, {"extensions/KHR_materials_iridescence/iridescenceThicknessMaximum", Value::IridescenceThicknessMaximum}, {"extensions/KHR_materials_anisotropy/anisotropyStrength", Value::AnisotropyStrength}, {"extensions/KHR_materials_anisotropy/anisotropyRotation", Value::AnisotropyRotation}, {"extensions/KHR_materials_diffuse_transmission/diffuseTransmissionFactor", Value::DiffuseTransmissionFactor}, {"extensions/KHR_materials_diffuse_transmission/diffuseTransmissionColorFactor", Value::DiffuseTransmissionColorFactor}, {"extensions/KHR_materials_scatter/scatterStrengthFactor", Value::ScatterStrengthFactor}, {"extensions/KHR_materials_scatter/multiscatterColorFactor", Value::MultiscatterColorFactor}, {"extensions/KHR_materials_scatter/scatterAnisotropy", Value::ScatterAnisotropy}, {"extensions/KHR_materials_retroreflection/retroreflectionFactor", Value::RetroreflectionFactor}}};
    };

    // The textures of materials whose `KHR_texture_transform` the pointers name after `/materials/<index>/`.
    class PointerTexturePaths final : public core::EnumTable<GltfAnimationPointer3D::Texture, PointerTexturePaths> {
      public:
        static constexpr std::array<Entry, 22> kNames{{{"pbrMetallicRoughness/baseColorTexture", Value::BaseColor}, {"pbrMetallicRoughness/metallicRoughnessTexture", Value::MetallicRoughness}, {"normalTexture", Value::Normal}, {"occlusionTexture", Value::Occlusion}, {"emissiveTexture", Value::Emissive}, {"extensions/KHR_materials_clearcoat/clearcoatTexture", Value::Clearcoat}, {"extensions/KHR_materials_clearcoat/clearcoatRoughnessTexture", Value::ClearcoatRoughness}, {"extensions/KHR_materials_clearcoat/clearcoatNormalTexture", Value::ClearcoatNormal}, {"extensions/KHR_materials_specular/specularTexture", Value::Specular}, {"extensions/KHR_materials_specular/specularColorTexture", Value::SpecularColor}, {"extensions/KHR_materials_sheen/sheenColorTexture", Value::SheenColor}, {"extensions/KHR_materials_sheen/sheenRoughnessTexture", Value::SheenRoughness}, {"extensions/KHR_materials_iridescence/iridescenceTexture", Value::Iridescence}, {"extensions/KHR_materials_iridescence/iridescenceThicknessTexture", Value::IridescenceThickness}, {"extensions/KHR_materials_anisotropy/anisotropyTexture", Value::Anisotropy}, {"extensions/KHR_materials_diffuse_transmission/diffuseTransmissionTexture", Value::DiffuseTransmission}, {"extensions/KHR_materials_diffuse_transmission/diffuseTransmissionColorTexture", Value::DiffuseTransmissionColor}, {"extensions/KHR_materials_scatter/scatterStrengthTexture", Value::ScatterStrength}, {"extensions/KHR_materials_scatter/multiscatterColorTexture", Value::MultiscatterColor}, {"extensions/KHR_materials_transmission/transmissionTexture", Value::Transmission}, {"extensions/KHR_materials_volume/thicknessTexture", Value::Thickness}, {"extensions/KHR_materials_retroreflection/retroreflectionTexture", Value::Retroreflection}}};
    };

    // The properties of the videos of `KHR_texture_video` that the pointers name after `/textures/<index>/`.
    class PointerVideoPaths final : public core::EnumTable<GltfAnimationPointer3D::Property, PointerVideoPaths> {
      public:
        static constexpr std::array<Entry, 2> kNames{{{"extensions/KHR_texture_video/playhead", Value::VideoPlayhead}, {"extensions/KHR_texture_video/loop", Value::VideoLoop}}};
    };

    // The kinds of the nodes of `KHR_audio_graph`.
    class AudioNodeKinds final : public core::EnumTable<audio::SoundGraph::Kind, AudioNodeKinds> {
      public:
        static constexpr std::array<Entry, 16> kNames{{{"oscillator", Value::Oscillator}, {"gain", Value::Gain}, {"delay", Value::Delay}, {"waveshaper", Value::Waveshaper}, {"lowpass", Value::Lowpass}, {"highpass", Value::Highpass}, {"bandpass", Value::Bandpass}, {"lowshelf", Value::LowShelf}, {"highshelf", Value::HighShelf}, {"peaking", Value::Peak}, {"notch", Value::Notch}, {"allpass", Value::Allpass}, {"splitter", Value::ChannelSplitter}, {"channelmerger", Value::ChannelMerger}, {"channelmixer", Value::ChannelMixer}, {"audiomixer", Value::AudioMixer}}};
    };

    // The factors that the waveshapers of `KHR_audio_graph` sample faster by.
    class Oversamples final : public core::EnumTable<std::uint32_t, Oversamples> {
      public:
        static constexpr std::array<Entry, 3> kNames{{{"none", 1U}, {"2x", 2U}, {"4x", 4U}}};
    };

    // The properties of the nodes of `KHR_audio_graph` that the pointers name after `/extensions/KHR_audio_graph/graphs/<graph>/nodes/<index>/`.
    class PointerAudioNodePaths final : public core::EnumTable<GltfAnimationPointer3D::Property, PointerAudioNodePaths> {
      public:
        static constexpr std::array<Entry, 6> kNames{{{"params/gain", Value::AudioGain}, {"params/delayTime", Value::AudioDelayTime}, {"params/frequency", Value::AudioFrequency}, {"params/qualityFactor", Value::AudioQualityFactor}, {"params/detune", Value::AudioDetune}, {"bypass", Value::AudioBypass}}};
    };

    // The properties of the sources of `KHR_audio_emitter` that the pointers of `KHR_audio_graph` name after `/extensions/KHR_audio_emitter/sources/<index>/`.
    class PointerAudioSourcePaths final : public core::EnumTable<GltfAnimationPointer3D::Property, PointerAudioSourcePaths> {
      public:
        static constexpr std::array<Entry, 6> kNames{{{"extensions/KHR_audio_graph/loopStart", Value::AudioLoopStart}, {"extensions/KHR_audio_graph/loopEnd", Value::AudioLoopEnd}, {"extensions/KHR_audio_graph/offset", Value::AudioOffset}, {"extensions/KHR_audio_graph/when", Value::AudioWhen}, {"extensions/KHR_audio_graph/duration", Value::AudioDuration}, {"extensions/KHR_audio_graph/playbackRate", Value::AudioPlaybackRate}}};
    };

    // The properties of `KHR_texture_transform` that the pointers name after the path of a texture.
    class PointerTransformPaths final : public core::EnumTable<GltfAnimationPointer3D::Property, PointerTransformPaths> {
      public:
        static constexpr std::array<Entry, 3> kNames{{{"extensions/KHR_texture_transform/offset", Value::TextureOffset}, {"extensions/KHR_texture_transform/rotation", Value::TextureRotation}, {"extensions/KHR_texture_transform/scale", Value::TextureScale}}};
    };

    [[nodiscard]] static std::optional<GltfAccessor3D::ComponentType> findComponentType(std::uint64_t value) noexcept;
    // The number that the format writes for a type of components, such as 5126 for floats.
    [[nodiscard]] static std::uint64_t getComponentTypeCode(GltfAccessor3D::ComponentType componentType) noexcept;
    [[nodiscard]] static std::uint64_t getTargetCode(GltfBufferView3D::Target target) noexcept;
    [[nodiscard]] static std::uint64_t getFilterCode(GltfSampler3D::Filter filter) noexcept;
    [[nodiscard]] static std::uint64_t getWrapCode(GltfSampler3D::Wrap wrap) noexcept;
    [[nodiscard]] static std::optional<GltfBufferView3D::Target> findTarget(std::uint64_t value) noexcept;
    [[nodiscard]] static std::optional<GltfSampler3D::Filter> findFilter(std::uint64_t value) noexcept;
    [[nodiscard]] static std::optional<GltfSampler3D::Wrap> findWrap(std::uint64_t value) noexcept;

    // Names a type of accessor and a type of its components as the format writes them, such as `VEC3` of unsigned shorts, for messages.
    [[nodiscard]] static std::string describeFormat(GltfAccessor3D::Type type, GltfAccessor3D::ComponentType componentType, bool normalized);

    [[nodiscard]] static bool isFloating(GltfAccessor3D::ComponentType componentType) noexcept;
    [[nodiscard]] static double getLowest(GltfAccessor3D::ComponentType componentType) noexcept;
    [[nodiscard]] static double getHighest(GltfAccessor3D::ComponentType componentType) noexcept;

    // An extension of textures that names an image of a format besides PNG and JPEG in its `source`, with the media type of that image and the name of its format for messages.
    struct ImageSource {
        std::string_view extension;
        std::string_view mimeType;
        std::string_view format;
    };

    // The names of the extensions that both the reader and the writer know by name, and the key of the extras that holds the shares of the screen of the levels of detail.
    static constexpr std::string_view kLightsPunctual = "KHR_lights_punctual";
    static constexpr std::string_view kGpuInstancing = "EXT_mesh_gpu_instancing";
    static constexpr std::string_view kMaterialsVariants = "KHR_materials_variants";
    static constexpr std::string_view kGaussianSplatting = "KHR_gaussian_splatting";
    static constexpr std::string_view kSpzCompression = "KHR_gaussian_splatting_compression_spz_2";
    static constexpr std::string_view kPointOctree = "HAYLEN_point_octree";
    static constexpr std::string_view kInteractivity = "KHR_interactivity";
    static constexpr std::string_view kXmp = "KHR_xmp_json_ld";
    static constexpr std::string_view kLightmap = "HAYLEN_lightmap";
    static constexpr std::string_view kLightProbes = "HAYLEN_light_probes";
    static constexpr std::string_view kReflectionProbe = "HAYLEN_reflection_probe";
    static constexpr std::string_view kLod = "MSFT_lod";
    static constexpr std::string_view kLodErrors = "HAYLEN_lod_errors";
    static constexpr std::string_view kMeshManifold = "EXT_mesh_manifold";
    static constexpr std::string_view kImageLights = "EXT_lights_image_based";
    static constexpr std::string_view kLightProfiles = "EXT_lights_ies";
    static constexpr std::string_view kMaterialShader = "HAYLEN_material_shader";
    static constexpr std::string_view kTextureVideo = "KHR_texture_video";
    static constexpr std::string_view kAudioEmitter = "KHR_audio_emitter";
    static constexpr std::string_view kAudioGraph = "KHR_audio_graph";
    static constexpr std::string_view kScreenCoverage = "MSFT_screencoverage";
    static constexpr std::string_view kAnimationPointer = "KHR_animation_pointer";

    // The extensions that compress the bytes of buffer views with the codecs of meshoptimizer, the one of several vendors and the one of Khronos, which adds version 1 of the vertex codec and the color filter.
    static constexpr std::array<std::string_view, 2> kMeshoptExtensions{"EXT_meshopt_compression", "KHR_meshopt_compression"};

    static constexpr std::array<ImageSource, 2> kImageSources{{{"EXT_texture_webp", "image/webp", "WebP"}, {"KHR_texture_basisu", "image/ktx2", "KTX2"}}};

    // The extension that brings images of a media type, or none for a type that the source of a texture names, such as PNG and JPEG.
    [[nodiscard]] static const ImageSource* findImageSource(std::string_view mimeType) noexcept;

    // The extension that a file uses to hold images of a media type, or an empty text for PNG and JPEG and for a type of an extension that the reader does not know, which the file may use without requiring it.
    [[nodiscard]] static std::string_view findImageExtension(std::string_view mimeType) noexcept;

  private:
    static const std::array<std::pair<std::uint64_t, GltfAccessor3D::ComponentType>, 7> kComponentTypes;
    static const std::array<std::pair<std::uint64_t, GltfBufferView3D::Target>, 2> kTargets;
    static const std::array<std::pair<std::uint64_t, GltfSampler3D::Filter>, 6> kFilters;
    static const std::array<std::pair<std::uint64_t, GltfSampler3D::Wrap>, 3> kWraps;
    static const std::array<std::pair<std::string_view, std::string_view>, 3> kImageExtensions;

    template <typename Value, std::size_t Size> [[nodiscard]] static std::uint64_t findCode(const std::array<std::pair<std::uint64_t, Value>, Size>& table, Value value) noexcept {
        return std::ranges::find(table, value, &std::pair<std::uint64_t, Value>::second)->first;
    }

    template <typename Key, typename Value, std::size_t Size> [[nodiscard]] static std::optional<Value> lookUp(const std::array<std::pair<Key, Value>, Size>& table, Key key) noexcept {
        for (const auto& [name, value] : table) {
            if (name == key) {
                return value;
            }
        }

        return std::nullopt;
    }
};

} // namespace haylen::gltf
