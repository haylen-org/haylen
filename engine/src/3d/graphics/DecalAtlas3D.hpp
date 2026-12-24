#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics3d {

// The textures of the decals and the cookies of the lights that the views of the renderer draw, one texture array that every lit surface reads: each texture lies in a layer of its own at the size of the array with its mip levels, whatever its size and format, since a draw reads the textures of every decal and light around it at once. A layer keeps its texture while decals or lights ask for it, takes it again once its pixels change, and goes to another texture after none asked for it for `kKeptFrames` frames, or sooner once an array of `kMaxLayers` layers has none free. The array grows to twice its layers while the textures of a frame outgrow it, up to `kMaxLayers`.
class DecalAtlas3D final {
  public:
    // What a texture holds: values as they are, such as normals, a base color, whose layer holds its colors times its alpha, or another color. Every color lies in its layer encoded with the curve of sRGB.
    enum class Content : std::uint8_t {
        Values,
        BaseColor,
        Color,
    };

    // The layers of the textures of a decal, each counted from 1, and 0 for a texture that the decal lacks.
    struct Layers {
        int baseColor = 0;
        int normal = 0;
        int orm = 0;
        int emissive = 0;
    };

    // The most layers of the array, which every device holds and which a record of a decal packs into a byte each.
    static constexpr int kMaxLayers = 255;
    static constexpr int kFirstLayers = 8;
    static constexpr std::uint64_t kKeptFrames = 120;

    // Takes the side in pixels of the layers, a power of 2.
    DecalAtlas3D(graphics::Device& graphics, graphics::FrameComposer& frames, const Shaders3D& packages, int layerSide);

    // The layers of the textures of a decal of the frame, which `render` fills before the views draw. Throws `std::length_error` for a frame that asks for more textures than `kMaxLayers`.
    [[nodiscard]] Layers request(const RenderWorld3D::DecalOptions& decal, std::uint64_t frame);

    // The layer of the cookie of a light of the frame, counted from 1, as `request` gives those of a decal.
    [[nodiscard]] int requestCookie(const graphics::Texture& cookie, std::uint64_t frame);

    // Records the passes that copy the textures that the frame asked for and that the array does not hold yet, once for each frame.
    void render(std::uint64_t frame);

    // Lets go of the textures that no decal and no light asked for in the last `kKeptFrames` frames, and of the array once none is left.
    void endFrame(std::uint64_t frame);

    // Copies every texture again, since the array that held them went with its GPU device. A texture whose pixels come back later copies once more by its revision.
    void forgetCopies() noexcept;

    // The texture array, or no image while no decal and no light of a frame has a texture.
    [[nodiscard]] gpu::Device::Image getImage() const noexcept {
        return image.get();
    }

  private:
    // The texture of a layer with what it holds, the revision of its pixels and the last write of the GPU into it that the layer took and the frame that last asked for it, or no texture for a layer that is free.
    struct Layer {
        graphics::Texture texture{};
        Content content = Content::Values;
        std::uint64_t revision = 0;
        std::uint64_t lastWrite = 0;
        std::uint64_t usedFrame = 0;
        bool waits = false;
    };

    struct CopyBlock {
        std::array<float, 4> settings{};
    };

    static constexpr gpu::Device::PixelFormat kFormat = gpu::Device::PixelFormat::Rgba8;
    static constexpr std::string_view kProgram = "decals3d_copy";

    // The most lookups along each side of the texels that a pixel of a layer covers, which the program bounds its loops by.
    static constexpr float kMaxLookups = 16.0F;

    [[nodiscard]] int find(const graphics::Texture& texture, Content content, std::uint64_t frame);

    // A layer for a texture that is new to the array: a free one, a new one, or the one that waited longest since a frame asked for it.
    [[nodiscard]] Layer& takeLayer(std::uint64_t frame);
    void prepareImage();

    // Draws the texture of a layer into every mip level of it, each from the texture itself, so a change of one texture touches no other layer.
    void copy(const Layer& layer, std::size_t place);
    [[nodiscard]] CopyBlock getSettings(const Layer& layer, int levelSide) const noexcept;

    graphics::Device& device;
    graphics::FrameComposer& composer;
    const Shaders3D& shaders;
    std::optional<graphics::Shader> shader;
    int side = 0;
    int levels = 1;
    std::vector<Layer> layers;
    std::size_t imageLayers = 0;
    graphics::GpuObject<gpu::Device::Image> image;
    std::uint64_t renderedFrame = 0;
};

} // namespace haylen::graphics3d
