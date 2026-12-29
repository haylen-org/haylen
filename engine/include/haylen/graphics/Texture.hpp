#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/gpu/BorderColor.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/Wrap.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::core {
template <typename T> class TypeBuilder;
}

namespace haylen::graphics {

class TextureResource;

// Shared handle to a GPU texture. The GPU resource is released on the frame thread after the last handle goes away.
class Texture final {
  public:
    // `Nearest` reads the closest pixel of the texture and `Linear` blends the pixels around the point. `PixelArt` keeps every pixel of a texture drawn larger in one flat color and blends two of them only along their border, within one pixel of the destination, so pixel art stays sharp and even at any scale and turn of a 2D draw. It draws a texture smaller, and in the draws of 3D, like `Linear` with one sample of anisotropic filtering.
    enum class Filter : std::uint8_t {
        Nearest,
        Linear,
        PixelArt,
    };

    // How the texture reads coordinates outside it, along each axis. `Border` reads the border color, on a device whose capabilities have border colors.
    using Wrap = haylen::gpu::Wrap;

    using BorderColor = haylen::gpu::BorderColor;

    // The color space of the values of a texture: colors with the primaries of sRGB encoded with its curve, as the pixels of most images are, colors with the primaries of Display P3 encoded with the same curve, or values as they are, such as linear light, normals and the metallic, roughness and occlusion of a surface. An image of Display P3 reaches the GPU with its colors brought to the primaries of sRGB, as half floats whose curve continues past 0 and 1, so it keeps the colors that sRGB cannot show and holds `Srgb` values from then on.
    enum class ColorSpace : std::uint8_t {
        Srgb,
        DisplayP3,
        Linear,
    };

    struct Options {
        // The filter of a texture drawn at its size or larger. Unset, the texture takes the filter that the app draws with, `Device::getDefaultFilter`, or `Nearest` in a format of floats of 32 bits and in any other one that the device samples only without filtering.
        std::optional<Filter> filter{};

        // The filter of a texture drawn smaller than its size and the blend between its mipmaps. Unset, both follow `filter`, which then stays the filter of a texture drawn larger alone, such as pixel art with hard pixels up close that shrinks smoothly far away.
        std::optional<Filter> minFilter{};
        std::optional<Filter> mipFilter{};
        Wrap wrapU = Wrap::Clamp;
        Wrap wrapV = Wrap::Clamp;
        Wrap wrapW = Wrap::Clamp;

        // Keeps smaller copies of the image down to one pixel, which a texture drawn smaller than its size samples, blended by `mipFilter`. Unset, a texture made from an image keeps them when the filter that draws it smaller is linear, so art drawn far below its size stays smooth, while pixel art with the nearest filter keeps its hard pixels. Render targets and textures that change in place keep them only when it is `true`, and the GPU generates them.
        std::optional<bool> mipmaps{};

        // The most samples of anisotropic filtering, which a texture drawn much smaller along one side than the other takes along its longer side. Unset, a texture with mipmaps that the filter `Linear` draws larger and no `Nearest` draws smaller takes the most that the device has, and the others take one.
        std::optional<int> anisotropy{};

        // The bias that the sampler adds to the level of detail of each lookup, which a negative value sharpens, on a device whose capabilities take one, and the levels of detail that lookups stay within.
        float lodBias = 0.0F;
        float minLod = 0.0F;
        float maxLod = 1000.0F;

        BorderColor borderColor = BorderColor::TransparentBlack;

        // The color space of the pixels the texture is made from. Unset, a texture in the format `Rgba8` or `Bgra8`, such as one made from an image, holds `Srgb` values, a format of sRGB, such as `Rgba8Srgb` or `Bc7Srgb`, also holds them and decodes them as it samples, and every other format holds `Linear` values. Only a texture made from an image takes `DisplayP3`, and a format of sRGB takes only `Srgb`.
        std::optional<ColorSpace> colorSpace{};

        // Whether the graphics device keeps a compressed copy of the pixels that the texture was made from, which bring it back once another GPU device replaced a lost one. An app that prefers the memory turns it off and fills the texture again by itself. A dynamic texture and a render target keep no copy.
        bool keepContent = true;

        // Whether the event `graphicsRestored` names it once it came back empty from another GPU device that replaced a lost one, so whoever made it fills it again. What the engine and its plugins fill or draw again by themselves turns it off.
        bool announcesLoss = true;

        // The filter that the options name, or `Linear`, the default of an app that names none.
        [[nodiscard]] constexpr Filter getFilter() const noexcept {
            return filter.value_or(Filter::Linear);
        }

        [[nodiscard]] constexpr Filter getMinFilter() const noexcept {
            return minFilter.value_or(getFilter());
        }

        [[nodiscard]] constexpr Filter getMipFilter() const noexcept {
            return mipFilter.value_or(getFilter());
        }

        // Tells whether a lookup blends the pixels of a level at any size.
        [[nodiscard]] constexpr bool blendsPixels() const noexcept {
            return getFilter() != Filter::Nearest || getMinFilter() != Filter::Nearest;
        }

        // Tells whether a lookup blends pixels, those of a level or those of two mip levels, which takes a format that the device filters.
        [[nodiscard]] constexpr bool filters() const noexcept {
            return blendsPixels() || getMipFilter() != Filter::Nearest;
        }

        // Tells whether a texture made from an image with these options keeps mipmaps.
        [[nodiscard]] constexpr bool hasMipmaps() const noexcept {
            return mipmaps.value_or(getMinFilter() != Filter::Nearest);
        }

        // The samples of anisotropic filtering that a sampler of the options takes on a device with `most` of them: those that the options ask for, or the most for a texture that takes several, and otherwise one.
        [[nodiscard]] constexpr int getAnisotropy(int most) const noexcept {
            return anisotropy.value_or(takesAnisotropy() ? most : 1);
        }

        // Tells whether lookups with the options may take several samples along the longer side of the texture. The filter `PixelArt` blends its pixels across one pixel of the destination by itself and moves the points that it reads, so samples along the way between two of those points would blur what it keeps flat.
        [[nodiscard]] constexpr bool takesAnisotropy() const noexcept {
            return mipmaps.value_or(false) && getFilter() == Filter::Linear && getMinFilter() != Filter::Nearest && getMipFilter() != Filter::Nearest;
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

    // The name of a type of texture from `core::EnumNames<gpu::Device::TextureType>::kNames`: `flat`, `array`, `volume`, `cube` or `cubeArray`.
    [[nodiscard]] static std::string_view typeName(gpu::Device::TextureType value) noexcept;

    static void describe(core::TypeBuilder<Texture>& type);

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

    // The layers that a mip level holds, which are the slices of that level for a volume and the layers of the texture for the other types.
    [[nodiscard]] int getLevelLayers(int mipLevel) const noexcept;

    // The slices of a volume, and 1 for the other types.
    [[nodiscard]] int getDepth() const noexcept;

    // The mip levels of the texture, 1 for a texture without mipmaps.
    [[nodiscard]] int getMipLevels() const noexcept;

    // Whether the texture loads its mip levels from its file as draws ask for them, and the first of the levels that it holds, which is 0 for a texture that holds every level.
    [[nodiscard]] bool isStreamed() const noexcept;
    [[nodiscard]] int getLoadedLevel() const noexcept;

    // Whether the texture is a view of a range of the mip levels and layers of another texture.
    [[nodiscard]] bool isView() const noexcept;

    // Whether compute programs write the texture, a storage texture or a view of one, through the storage images of their dispatches.
    [[nodiscard]] bool isStorage() const noexcept;

    // Whether every pixel is known to be opaque, so nothing under a draw of the whole texture shows. True for a file without transparent pixels, which the load finds out off the frame thread, and false for a render target, for a texture that changes in place, for one made in code from pixels and for a file in a compressed format with alpha.
    [[nodiscard]] bool isOpaque() const noexcept;

    // The path of the package that the texture loaded from, which saved node trees and maps name it by, or an empty text for a texture made in code and for a view.
    [[nodiscard]] std::string_view getPath() const noexcept;

    // The name that the debug tools and the messages of failures show, such as the path of the package, the address that an image came from or the name of an attachment of a renderer, or an empty text.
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
    static constexpr std::array<Entry, 3> kNames{{{"nearest", Value::Nearest}, {"linear", Value::Linear}, {"pixelArt", Value::PixelArt}}};
};

template <> struct EnumNames<haylen::graphics::Texture::ColorSpace> : EnumTable<haylen::graphics::Texture::ColorSpace> {
    static constexpr std::array<Entry, 3> kNames{{{"srgb", Value::Srgb}, {"displayP3", Value::DisplayP3}, {"linear", Value::Linear}}};
};

} // namespace haylen::core
