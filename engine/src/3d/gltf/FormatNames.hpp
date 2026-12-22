#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/gltf/Accessor.hpp"
#include "haylen/3d/gltf/Animation.hpp"
#include "haylen/3d/gltf/BufferView.hpp"
#include "haylen/3d/gltf/Camera.hpp"
#include "haylen/3d/gltf/Light.hpp"
#include "haylen/3d/gltf/Material.hpp"
#include "haylen/3d/gltf/Sampler.hpp"
#include "haylen/animation/Interpolation.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::gltf {

// The values that the glTF format writes for its enums, the numbers of the graphics API it grew from and its own strings, and the bounds that the validation of the data takes from the official validator of glTF.
class FormatNames final {
  public:
    // How far a unit vector or a unit quaternion may be from a length of one, slightly more than the error that quantizing to signed bytes leaves.
    static constexpr double kUnitLengthThresholdVec3 = 0.00674;
    static constexpr double kUnitLengthThresholdVec4 = 0.00769;

    // The types of accessors, such as `VEC3`.
    class AccessorTypes final : public core::EnumTable<Accessor::Type, AccessorTypes> {
      public:
        static constexpr std::array<Entry, 7> kNames{{{"SCALAR", Value::Scalar}, {"VEC2", Value::Vec2}, {"VEC3", Value::Vec3}, {"VEC4", Value::Vec4}, {"MAT2", Value::Mat2}, {"MAT3", Value::Mat3}, {"MAT4", Value::Mat4}}};
    };

    // The alpha modes of materials, such as `MASK`.
    class AlphaModes final : public core::EnumTable<Material::AlphaMode, AlphaModes> {
      public:
        static constexpr std::array<Entry, 3> kNames{{{"OPAQUE", Value::Opaque}, {"MASK", Value::Mask}, {"BLEND", Value::Blend}}};
    };

    // The types of cameras.
    class CameraTypes final : public core::EnumTable<Camera::Type, CameraTypes> {
      public:
        static constexpr std::array<Entry, 2> kNames{{{"perspective", Value::Perspective}, {"orthographic", Value::Orthographic}}};
    };

    // The types of the lights of `KHR_lights_punctual`.
    class LightTypes final : public core::EnumTable<Light::Type, LightTypes> {
      public:
        static constexpr std::array<Entry, 3> kNames{{{"directional", Value::Directional}, {"point", Value::Point}, {"spot", Value::Spot}}};
    };

    // The modes of the compressed streams of buffer views, such as `TRIANGLES`.
    class CompressionModes final : public core::EnumTable<BufferView::Compression::Mode, CompressionModes> {
      public:
        static constexpr std::array<Entry, 3> kNames{{{"ATTRIBUTES", Value::Attributes}, {"TRIANGLES", Value::Triangles}, {"INDICES", Value::Indices}}};
    };

    // The filters of the compressed streams of buffer views, such as `OCTAHEDRAL`.
    class CompressionFilters final : public core::EnumTable<BufferView::Compression::Filter, CompressionFilters> {
      public:
        static constexpr std::array<Entry, 5> kNames{{{"NONE", Value::None}, {"OCTAHEDRAL", Value::Octahedral}, {"QUATERNION", Value::Quaternion}, {"EXPONENTIAL", Value::Exponential}, {"COLOR", Value::Color}}};
    };

    // The interpolations of the samplers of animations, such as `CUBICSPLINE`.
    class Interpolations final : public core::EnumTable<animation::Interpolation, Interpolations> {
      public:
        static constexpr std::array<Entry, 3> kNames{{{"STEP", Value::Step}, {"LINEAR", Value::Linear}, {"CUBICSPLINE", Value::CubicSpline}}};
    };

    // The properties of nodes that the channels of animations move.
    class Paths final : public core::EnumTable<Animation::Path, Paths> {
      public:
        static constexpr std::array<Entry, 4> kNames{{{"translation", Value::Translation}, {"rotation", Value::Rotation}, {"scale", Value::Scale}, {"weights", Value::Weights}}};
    };

    [[nodiscard]] static std::optional<Accessor::ComponentType> findComponentType(std::uint64_t value) noexcept;
    [[nodiscard]] static std::optional<BufferView::Target> findTarget(std::uint64_t value) noexcept;
    [[nodiscard]] static std::optional<Sampler::Filter> findFilter(std::uint64_t value) noexcept;
    [[nodiscard]] static std::optional<Sampler::Wrap> findWrap(std::uint64_t value) noexcept;

    // Names a type of accessor and a type of its components as the format writes them, such as `VEC3` of unsigned shorts, for messages.
    [[nodiscard]] static std::string describeFormat(Accessor::Type type, Accessor::ComponentType componentType, bool normalized);

    [[nodiscard]] static bool isFloating(Accessor::ComponentType componentType) noexcept;
    [[nodiscard]] static double getLowest(Accessor::ComponentType componentType) noexcept;
    [[nodiscard]] static double getHighest(Accessor::ComponentType componentType) noexcept;

    // An extension of textures that names an image of a format besides PNG and JPEG in its `source`, with the media type of that image and the name of its format for messages.
    struct ImageSource {
        std::string_view extension;
        std::string_view mimeType;
        std::string_view format;
    };

    // The extensions that compress the bytes of buffer views with the codecs of meshoptimizer, the one of several vendors and the one of Khronos, which adds version 1 of the vertex codec and the color filter.
    static constexpr std::array<std::string_view, 2> kMeshoptExtensions{"EXT_meshopt_compression", "KHR_meshopt_compression"};

    static constexpr std::array<ImageSource, 2> kImageSources{{{"EXT_texture_webp", "image/webp", "WebP"}, {"KHR_texture_basisu", "image/ktx2", "KTX2"}}};

    // Tells whether a file may hold an image of a media type: PNG and JPEG always, and the formats of an extension that the file uses.
    [[nodiscard]] static bool isImageTypeEnabled(std::string_view mimeType, const std::vector<std::string>& extensionsUsed);

  private:
    static const std::array<std::pair<std::uint64_t, Accessor::ComponentType>, 7> kComponentTypes;
    static const std::array<std::pair<std::uint64_t, Sampler::Filter>, 6> kFilters;
    static const std::array<std::pair<std::uint64_t, Sampler::Wrap>, 3> kWraps;
    static const std::array<std::pair<std::string_view, std::string_view>, 3> kImageExtensions;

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
