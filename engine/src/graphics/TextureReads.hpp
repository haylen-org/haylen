#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "graphics/Readbacks.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics {

class FrameComposer;

// Draws the layers of textures that callers asked to read into render targets, which the reads of the device then copy back, since a GPU device reads back render targets alone while a texture may be compressed, a face of a cube or a slice of a volume. A target of 8 bits holds the bytes of a pixel, and the light of a format that holds more takes four of them, one for the bits of the float of each channel, so it reaches the CPU exactly on every graphics API.
class TextureReads final {
  public:
    void read(const Texture& texture, Device::TextureLayer place, Readbacks::TargetCallback done);

    // Draws every layer that waits, once the passes that render into textures ran, and hands its target to the reads. A layer whose target or program cannot be made fails its own read, whose callback runs in this call.
    void draw(Device& device, Readbacks& readbacks);

    // Draws the first level of a flat texture over an image of its size and of a format that the device draws into, in the frame of the composer before its dispatches, with every channel as the texture holds it. The owner keeps the image.
    void copy(FrameComposer& composer, const Texture& source, gpu::Device::Image image, gpu::Device::PixelFormat format, std::shared_ptr<const void> owner);

    void cancel() noexcept;

    // Lets go of the program, before the device that owns it goes.
    void clear() noexcept;

    [[nodiscard]] std::size_t getPendingCount() const noexcept {
        return waiting.size();
    }

  private:
    struct Waiting {
        Texture texture;
        Device::TextureLayer place;
        Readbacks::TargetCallback done;
    };

    // The uniform blocks of the program, laid out under the std140 rules: the mip level, the layer, the side of the faces of a cube and whether the sampler decoded the colors from the curve of sRGB, and the turn of the positions in clip space.
    struct PlaceParams {
        std::array<float, 4> place{};
    };

    struct TurnParams {
        std::array<float, 4> turn{};
    };

    static constexpr int kImageSlot = 0;
    static constexpr int kSamplerSlot = 0;
    static constexpr int kPlaceBlock = 0;
    static constexpr int kTurnBlock = 1;
    static constexpr std::size_t kChannels = 4;

    // The first key of the pipelines of copies, which each format follows, after the keys of the kinds of textures.
    static constexpr std::uint64_t kCopyKey = 256;

    [[nodiscard]] static std::string_view getProgramName(gpu::Device::TextureType type, bool floats) noexcept;
    [[nodiscard]] RenderTarget drawLayer(Device& device, const Texture& texture, Device::TextureLayer place, bool floats);
    [[nodiscard]] gpu::Device::Pipeline getPipeline(Device& device, gpu::Device::TextureType type, bool floats);

    // The pipeline of a program that draws into the count of colors of the format, which the shader keeps under the key.
    [[nodiscard]] gpu::Device::Pipeline getPipeline(Device& device, std::uint64_t key, std::string_view program, gpu::Device::PixelFormat format, std::size_t colors);

    std::vector<Waiting> waiting;
    std::optional<Shader> shader;
};

} // namespace haylen::graphics
