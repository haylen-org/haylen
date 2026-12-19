#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics {

class TextureResource;

// Shared handle to a GPU texture. The GPU resource is released on the frame thread after the last handle goes away.
class Texture final {
  public:
    enum class Filter : std::uint8_t {
        Nearest,
        Linear,
    };

    // How the texture reads coordinates outside it, along each axis. `Border` reads the border color, on a device whose capabilities have border colors.
    enum class Wrap : std::uint8_t {
        Clamp,
        Repeat,
        Mirror,
        Border,
    };

    enum class BorderColor : std::uint8_t {
        TransparentBlack,
        OpaqueBlack,
        OpaqueWhite,
    };

    // The color space of the values of a texture: colors with the primaries of sRGB encoded with its curve, as the pixels of most images are, colors with the primaries of Display P3 encoded with the same curve, or values as they are, such as linear light, normals and the metallic, roughness and occlusion of a surface. An image of Display P3 reaches the GPU with its colors brought to the primaries of sRGB, as half floats whose curve continues past 0 and 1, so it keeps the colors that sRGB cannot show and holds `Srgb` values from then on.
    enum class ColorSpace : std::uint8_t {
        Srgb,
        DisplayP3,
        Linear,
    };

    struct Options {
        Filter filter = Filter::Nearest;
        Wrap wrapU = Wrap::Clamp;
        Wrap wrapV = Wrap::Clamp;
        Wrap wrapW = Wrap::Clamp;

        // Keeps smaller copies of the image down to one pixel, which a texture drawn smaller than its size samples, with linear blending between them when the filter is linear. Unset, a texture made from an image keeps them when its filter is linear, so art drawn far below its size stays smooth, while pixel art with the nearest filter keeps its hard pixels. Render targets and textures that change in place never have them.
        std::optional<bool> mipmaps{};

        // The most samples of anisotropic filtering, which a texture drawn much smaller along one side than the other takes along its longer side. Unset, a texture with the linear filter and mipmaps takes the most that the device has, and the others take one.
        std::optional<int> anisotropy{};

        // The bias that the sampler adds to the level of detail of each lookup, which a negative value sharpens, on a device whose capabilities take one, and the levels of detail that lookups stay within.
        float lodBias = 0.0F;
        float minLod = 0.0F;
        float maxLod = 1000.0F;

        BorderColor borderColor = BorderColor::TransparentBlack;

        // The color space of the pixels the texture is made from. Unset, a texture in the format `Rgba8` or `Bgra8`, such as one made from an image, holds `Srgb` values, a format of sRGB, such as `Rgba8Srgb` or `Bc7Srgb`, also holds them and decodes them as it samples, and every other format holds `Linear` values. Only a texture made from an image takes `DisplayP3`, and a format of sRGB takes only `Srgb`.
        std::optional<ColorSpace> colorSpace{};

        // Tells whether a texture made from an image with these options keeps mipmaps.
        [[nodiscard]] constexpr bool hasMipmaps() const noexcept {
            return mipmaps.value_or(filter == Filter::Linear);
        }

        // Sets the wrap of every axis.
        constexpr void setWrap(Wrap value) noexcept {
            wrapU = value;
            wrapV = value;
            wrapW = value;
        }

        [[nodiscard]] constexpr bool operator==(const Options&) const noexcept = default;
    };

    Texture() = default;
    explicit Texture(std::shared_ptr<TextureResource> value) noexcept : resource(std::move(value)) {}

    // Resolves the filter names `nearest` and `linear` and the wrap names `clamp`, `repeat` and `mirror`.
    [[nodiscard]] static std::optional<Filter> filterFromName(std::string_view name) noexcept;
    [[nodiscard]] static std::string_view filterName(Filter value) noexcept;
    [[nodiscard]] static std::optional<Wrap> wrapFromName(std::string_view name) noexcept;
    [[nodiscard]] static std::string_view wrapName(Wrap value) noexcept;
    [[nodiscard]] static std::optional<BorderColor> borderColorFromName(std::string_view name) noexcept;
    [[nodiscard]] static std::string_view borderColorName(BorderColor value) noexcept;
    [[nodiscard]] static std::optional<ColorSpace> colorSpaceFromName(std::string_view name) noexcept;
    [[nodiscard]] static std::string_view colorSpaceName(ColorSpace value) noexcept;

    // The name of a type of texture from `gpu::Device::kTextureTypeNames`: `flat`, `array`, `volume`, `cube` or `cubeArray`.
    [[nodiscard]] static std::string_view typeName(gpu::Device::TextureType value) noexcept;

    [[nodiscard]] bool isValid() const noexcept {
        return resource != nullptr;
    }
    [[nodiscard]] int getWidth() const noexcept;
    [[nodiscard]] int getHeight() const noexcept;
    [[nodiscard]] math::Vec2 getSize() const noexcept;
    [[nodiscard]] std::uint32_t getId() const noexcept;
    [[nodiscard]] Options getOptions() const noexcept;

    // The pixel format of the texture on the GPU, such as `Rgba8` for the textures of images and a compressed format for a texture made from its blocks.
    [[nodiscard]] gpu::Device::PixelFormat getFormat() const noexcept;

    // The color space of the values the texture holds, `Srgb` or `Linear`, which is `Srgb` for a texture made from an image of Display P3.
    [[nodiscard]] ColorSpace getColorSpace() const noexcept;

    // Whether its samples arrive encoded with the curve of sRGB, which a renderer that works in linear light decodes: true for `Srgb` values in a format that the sampler does not decode, false for `Linear` values and for the formats of sRGB.
    [[nodiscard]] bool isSampledEncoded() const noexcept;

    // The type of the texture on the GPU: flat, an array of layers, a volume of slices, a cube or an array of cubes.
    [[nodiscard]] gpu::Device::TextureType getType() const noexcept;

    // The layers of an array, the six faces of a cube and six faces for each cube of a cube array, and 1 for a flat texture and a volume.
    [[nodiscard]] int getLayers() const noexcept;

    // The slices of a volume, and 1 for the other types.
    [[nodiscard]] int getDepth() const noexcept;

    // The mip levels of the texture, 1 for a texture without mipmaps.
    [[nodiscard]] int getMipLevels() const noexcept;

    // Whether the texture is a view of a range of the mip levels and layers of another texture.
    [[nodiscard]] bool isView() const noexcept;

    // The path of a texture that the assets loaded from the package, or an empty text for a texture made at run time.
    [[nodiscard]] std::string_view getLabel() const noexcept;
    [[nodiscard]] const std::shared_ptr<TextureResource>& getResource() const noexcept {
        return resource;
    }
    [[nodiscard]] bool operator==(const Texture& other) const noexcept {
        return resource == other.resource;
    }

  private:
    std::shared_ptr<TextureResource> resource;
};

} // namespace haylen::graphics

namespace haylen::core {

template <> struct EnumNames<haylen::graphics::Texture::Filter> : EnumTable<haylen::graphics::Texture::Filter> {
    static constexpr std::array<Entry, 2> kNames{{{"nearest", Value::Nearest}, {"linear", Value::Linear}}};
};

template <> struct EnumNames<haylen::graphics::Texture::Wrap> : EnumTable<haylen::graphics::Texture::Wrap> {
    static constexpr std::array<Entry, 4> kNames{{{"clamp", Value::Clamp}, {"repeat", Value::Repeat}, {"mirror", Value::Mirror}, {"border", Value::Border}}};
};

template <> struct EnumNames<haylen::graphics::Texture::BorderColor> : EnumTable<haylen::graphics::Texture::BorderColor> {
    static constexpr std::array<Entry, 3> kNames{{{"transparentBlack", Value::TransparentBlack}, {"opaqueBlack", Value::OpaqueBlack}, {"opaqueWhite", Value::OpaqueWhite}}};
};

template <> struct EnumNames<haylen::graphics::Texture::ColorSpace> : EnumTable<haylen::graphics::Texture::ColorSpace> {
    static constexpr std::array<Entry, 3> kNames{{{"srgb", Value::Srgb}, {"displayP3", Value::DisplayP3}, {"linear", Value::Linear}}};
};

} // namespace haylen::core
