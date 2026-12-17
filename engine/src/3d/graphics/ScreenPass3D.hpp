#pragma once

#include <cstddef>
#include <span>
#include <string_view>

#include "haylen/gpu/Device.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
class Shader;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// Draws the passes of the effects of 3D views that cover an image with one triangle of a program whose vertex stage is `screen_vs` of the shader library, whose settings, where it has any, take the uniform block of slot 0.
class ScreenPass3D final {
  public:
    // The bytes of one uniform block of a program and its slot.
    struct Uniforms {
        int slot = 0;
        std::span<const std::byte> bytes;
    };

    // The pipeline of a program of the shader that writes the channels of an image of the format, which the shader keeps under the index of the program, the format and the channels.
    [[nodiscard]] static gpu::Device::Pipeline getPipeline(graphics::Device& device, graphics::Shader& shader, std::size_t index, std::string_view program, gpu::Device::PixelFormat format, gpu::Device::ColorMask channels);

    // Draws the pipeline over the whole image of the attachment, `width` by `height` pixels, in a pass of its own.
    static void draw(graphics::Device& device, graphics::FrameComposer& composer, const gpu::Device::ColorAttachment& color, int width, int height, gpu::Device::Pipeline pipeline, const gpu::Device::Bindings& bindings, std::span<const std::byte> settings, std::string_view label);

    // Draws as `draw` does with every block of `uniforms` at its slot besides slot 1, which holds the turn of the vertex stage.
    static void drawUniforms(graphics::Device& device, graphics::FrameComposer& composer, const gpu::Device::ColorAttachment& color, int width, int height, gpu::Device::Pipeline pipeline, const gpu::Device::Bindings& bindings, std::span<const Uniforms> uniforms, std::string_view label);

  private:
    static constexpr int kSettingsBlock = 0;
    static constexpr int kTurnBlock = 1;
};

} // namespace haylen::graphics3d
