#pragma once

#include <array>
#include <memory>
#include <optional>
#include <vector>

#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::graphics {

class Device;
class TextureResource;

// Converts the frames of buffers of the platform that textures show, such as the frames of a camera or of a video that a plugin pushes, into the images of those textures with the stream program on the GPU, in the frame they arrive, so every renderer samples a frame as any other image and the buffer goes back to its producer once the conversion read it. The list of the frames that wait keeps its room from frame to frame, so a stream that shows a frame each frame allocates nothing here.
class StreamFrames final {
  public:
    // The format of the image that a frame of the format converts into: RGBA of 8 bits, or half floats for 10-bit video.
    [[nodiscard]] static gpu::Device::PixelFormat getImageFormat(gpu::Device::ExternalFrame::Format format) noexcept;

    // Keeps the frame that the device imported for the image of the texture until the next conversion, in place of a frame of the texture that still waits.
    void queue(Device& device, const std::shared_ptr<TextureResource>& resource, GpuObject<gpu::Device::Image> frame);

    // Draws every frame that waits into the image of its texture, which still shows that image, and lets go of the frames. The device calls it once per frame, after the uploads of textures and before the passes of the renderers.
    void convert(Device& device);

    // Lets go of the frames that wait and of the program, before the device that owns them goes.
    void clear() noexcept;

  private:
    struct Conversion {
        std::weak_ptr<TextureResource> texture;
        gpu::Device::Image image{};
        GpuObject<gpu::Device::Image> frame;
    };

    // The uniform block of the turn of the positions in clip space of the vertex stage of the program, laid out under the std140 rules.
    struct TurnParams {
        std::array<float, 4> turn{};
    };

    // The slots of the frame, its sampler and the turn of the program.
    static constexpr int kFrameSlot = 0;
    static constexpr int kSamplerSlot = 0;
    static constexpr int kTurnBlock = 1;

    void draw(Device& device, const TextureResource& texture, gpu::Device::Image frame);
    [[nodiscard]] gpu::Device::Pipeline getPipeline(Device& device, gpu::Device::PixelFormat format);

    std::vector<Conversion> waiting;
    std::optional<Shader> shader;
};

} // namespace haylen::graphics
