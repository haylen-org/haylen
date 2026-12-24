#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics3d {

// The textures of the materials that the paths of a world read, one texture array with a layer for each, since a path may meet any material and a program binds a few textures alone. Every layer has the size of the largest texture, up to `kMaxSide` pixels a side and as far as the array stays within `kMaxBytes`.
class TraceTextures3D final {
  public:
    // What a texture holds: values as they are, such as normals, or a color, whose layer keeps it with the curve of sRGB.
    enum class Content : std::uint8_t {
        Values,
        Color,
    };

    // The texture of a layer, or the layer of a texture array when `layer` is 0 or more.
    struct Source {
        graphics::Texture texture{};
        int layer = -1;
        Content content = Content::Values;

        [[nodiscard]] bool operator==(const Source&) const noexcept = default;
    };

    static constexpr std::size_t kMaxBytes = std::size_t{256} << 20U;
    static constexpr int kMaxSide = 2048;

    TraceTextures3D(graphics::Device& graphics, graphics::FrameComposer& frames, const Shaders3D& packages) noexcept;

    // Takes the textures, each of which lies in the layer of its place in the list. Returns whether the array has a layer for every one, and keeps what it holds otherwise.
    [[nodiscard]] bool setSources(std::vector<Source> value);

    // Records the passes that copy the textures whose pixels changed since the last copy, once for each frame before the paths run.
    void render();

    // Whether every layer holds the pixels that its texture has now.
    [[nodiscard]] bool isCurrent() const noexcept;

    // Lets go of the array and its textures, which the next list copies again.
    void clear() noexcept;

    // Grows with every change of the pixels of the array.
    [[nodiscard]] std::uint64_t getRevision() const noexcept {
        return revision;
    }

    // The array, which is white for a list without textures, and the sampler that reads it.
    [[nodiscard]] gpu::Device::Image getImage() const;
    [[nodiscard]] gpu::Device::Sampler getSampler() const;

  private:
    // A texture with the revision of its pixels and the last write of the GPU into it that its layer holds.
    struct Layer {
        Source source{};
        std::uint64_t revision = 0;
        std::uint64_t lastWrite = 0;
        bool waits = true;
    };

    struct CopyBlock {
        std::array<float, 4> settings{};
        std::array<float, 4> source{};
    };

    // The formats whose values leave the range from 0 to 1, which only a layer of floats keeps.
    static constexpr auto kWideFormats = std::to_array<gpu::Device::PixelFormat>({
        gpu::Device::PixelFormat::Rg11B10Float, gpu::Device::PixelFormat::R16Float, gpu::Device::PixelFormat::Rg16Float, gpu::Device::PixelFormat::Rgba16Float, gpu::Device::PixelFormat::R32Float, gpu::Device::PixelFormat::Rg32Float, gpu::Device::PixelFormat::Rgba32Float, gpu::Device::PixelFormat::Bc4Snorm, gpu::Device::PixelFormat::Bc5Snorm, gpu::Device::PixelFormat::Bc6hUfloat, gpu::Device::PixelFormat::Bc6hFloat, gpu::Device::PixelFormat::EacR11Snorm, gpu::Device::PixelFormat::EacRg11Snorm, gpu::Device::PixelFormat::Astc4x4Hdr, gpu::Device::PixelFormat::Astc5x4Hdr, gpu::Device::PixelFormat::Astc5x5Hdr, gpu::Device::PixelFormat::Astc6x5Hdr, gpu::Device::PixelFormat::Astc6x6Hdr, gpu::Device::PixelFormat::Astc8x5Hdr, gpu::Device::PixelFormat::Astc8x6Hdr, gpu::Device::PixelFormat::Astc8x8Hdr, gpu::Device::PixelFormat::Astc10x5Hdr, gpu::Device::PixelFormat::Astc10x6Hdr, gpu::Device::PixelFormat::Astc10x8Hdr, gpu::Device::PixelFormat::Astc10x10Hdr, gpu::Device::PixelFormat::Astc12x10Hdr, gpu::Device::PixelFormat::Astc12x12Hdr,
    });

    static constexpr std::string_view kPackage = "tracetextures3d";
    static constexpr std::string_view kTextureProgram = "tracetextures3d_texture";
    static constexpr std::string_view kLayerProgram = "tracetextures3d_layer";

    // The most lookups along each side of the texels that a pixel of a layer covers, which the programs bound their loops by.
    static constexpr float kMaxLookups = 16.0F;

    [[nodiscard]] bool holds(const Layer& layer) const noexcept;
    void prepareImage();
    void copy(const Source& source, std::size_t place);
    [[nodiscard]] CopyBlock getSettings(const Source& source) const noexcept;

    graphics::Device& device;
    graphics::FrameComposer& composer;
    const Shaders3D& shaders;
    std::optional<graphics::Shader> shader;
    std::vector<Layer> layers;
    int side = 0;
    int loggedSide = 0;
    gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Rgba8;
    graphics::GpuObject<gpu::Device::Image> image;
    std::uint64_t revision = 0;
};

} // namespace haylen::graphics3d
