#pragma once

#include <optional>
#include <string_view>

#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics3d {

// The layers of half floats that the lit surfaces read through one texture unit, all of one size: the transmittance map and the moments of the shadows with the pyramids of the soft ones, which lie over the shadow atlas at a size that stays the same whatever its shadow maps take, and come first once a frame needs them, and the pages of the reflection probes after them. An image that takes more layers keeps what the layers held, which a pass copies into it before the views draw.
class LightLayers3D final {
  public:
    // The layer of the transmittance map of transparent casters and that of the moments of the variance filters and the pyramids of the soft shadows.
    static constexpr int kTransmittanceLayer = 0;
    static constexpr int kMomentsLayer = 1;
    static constexpr gpu::Device::PixelFormat kFormat = gpu::Device::PixelFormat::Rgba16Float;

    // Takes the size of a layer in texels.
    LightLayers3D(graphics::Device& graphics, graphics::FrameComposer& frames, const Shaders3D& packages, int layerWidth, int layerHeight) noexcept;

    [[nodiscard]] int getWidth() const noexcept {
        return width;
    }
    [[nodiscard]] int getHeight() const noexcept {
        return height;
    }

    // Asks for the two layers of the shadows, which stay until `releaseShadows`.
    void requireShadows() noexcept {
        shadows = true;
    }

    // Lets go of the layers of the shadows between frames. An image that holds pages too loses them once `prepare` makes the next one, which takes the pages over.
    void releaseShadows() noexcept;

    // Makes the image that holds the layers of the shadows and a count of pages before the views draw. The image keeps its pages while a frame needs fewer of them, until none is left.
    void prepare(int pages);

    // Copies what the image before held into an image that took its place, before the first pass of the frame that draws into a layer.
    void render();

    // Forgets the image before, which went with its GPU device.
    void forget() noexcept;

    // The layer of a page of the reflection probes.
    [[nodiscard]] int getPageLayer(int page) const noexcept {
        return (shadows ? kShadowLayers : 0) + page;
    }

    // The image of the layers, or a white one while no frame needed any.
    [[nodiscard]] gpu::Device::Image getImage() const;

  private:
    // An image with the count of its layers for the shadows and of its pages.
    struct Layers {
        graphics::Texture texture{};
        int shadows = 0;
        int pages = 0;
    };

    static constexpr int kShadowLayers = 2;
    static constexpr std::string_view kProgram = "probe3d_layer";

    void copy(int from, int into);

    graphics::Device& device;
    graphics::FrameComposer& composer;
    const Shaders3D& shaders;
    std::optional<graphics::Shader> shader;
    int width = 0;
    int height = 0;
    bool shadows = false;
    Layers current;
    Layers previous;
};

} // namespace haylen::graphics3d
