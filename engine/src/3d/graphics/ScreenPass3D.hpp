#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "haylen/gpu/Device.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
class Shader;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// Draws the passes of the effects of 3D views that cover an image with one triangle of a program whose vertex stage is `screen_vs` or `stereo3d_vs` of the shader library, whose settings, where it has any, take the uniform block of slot 0. A view of two eyes draws its passes as passes of two views into the two layers of its images through the variants of its programs that take `stereo`, and every other view as passes of one view.
class ScreenPass3D final {
  public:
    // The bytes of one uniform block of a program and its slot.
    struct Uniforms {
        int slot = 0;
        std::span<const std::byte> bytes;
    };

    // How a pass writes light that is premultiplied by the share in its alpha: in the place of what the image holds, over it, which keeps the share that the light leaves, under it, which takes the share that the image leaves, or added to it with its alpha. Light that goes under gives the same image as light drawn first that the other goes over.
    enum class Layering : std::uint8_t {
        Replace,
        Over,
        Under,
        Add,
    };

    // The pipeline of a program of the shader that writes the channels of images of the format, one for each of its outputs, one or two, in passes of the count of views. The shader keeps it under the number of the program with everything else that it is made from, so no two programs of a shader ever share one, and finding it again allocates nothing.
    [[nodiscard]] static gpu::Device::Pipeline getPipeline(graphics::FrameComposer& composer, graphics::Shader& shader, std::string_view program, gpu::Device::PixelFormat format, gpu::Device::ColorMask channels, int views = 1, Layering layering = Layering::Replace, int outputs = 1);

    // The pipeline of the variant of the program with the features that draws passes of the count of views, as `getVariant` names it, which the shader keeps as the other `getPipeline` does.
    [[nodiscard]] static gpu::Device::Pipeline getPipeline(graphics::FrameComposer& composer, graphics::Shader& shader, std::string_view program, std::span<const std::string_view> features, gpu::Device::PixelFormat format, gpu::Device::ColorMask channels, int views, Layering layering = Layering::Replace, int outputs = 1);

    // The variant of the program with the features that draws passes of the count of views, which takes `stereo` for two views. Throws `std::invalid_argument` for a shader without that variant, which the 3D shader packages of the app leave out without the feature `stereoViews`.
    [[nodiscard]] static std::string getVariant(const graphics::Shader& shader, std::string_view program, std::span<const std::string_view> features, int views);

    // Draws the pipeline over the whole image of the attachment, `width` by `height` pixels, in a pass of its own of the count of views, which draws the layers of the attachment from its layer on. A pass whose pipeline still compiles draws nothing and counts as a draw that waits.
    static void draw(graphics::Device& device, graphics::FrameComposer& composer, const gpu::Device::ColorAttachment& color, int width, int height, gpu::Device::Pipeline pipeline, const gpu::Device::Bindings& bindings, std::span<const std::byte> settings, std::string_view label, int views = 1);

    // Draws as the other `draw` does into every attachment of `colors`, one for each output of the program.
    static void draw(graphics::Device& device, graphics::FrameComposer& composer, std::span<const gpu::Device::ColorAttachment> colors, int width, int height, gpu::Device::Pipeline pipeline, const gpu::Device::Bindings& bindings, std::span<const std::byte> settings, std::string_view label, int views = 1);

    // Draws as `draw` does with every block of `uniforms` at its slot besides slot 1, which holds the turn of the vertex stage.
    static void drawUniforms(graphics::Device& device, graphics::FrameComposer& composer, const gpu::Device::ColorAttachment& color, int width, int height, gpu::Device::Pipeline pipeline, const gpu::Device::Bindings& bindings, std::span<const Uniforms> uniforms, std::string_view label, int views = 1);

    // Draws as `draw` does into an image and into a depth image, for a program that writes its depth.
    static void drawDepth(graphics::Device& device, graphics::FrameComposer& composer, const gpu::Device::ColorAttachment& color, const gpu::Device::DepthStencilAttachment& depth, int width, int height, gpu::Device::Pipeline pipeline, const gpu::Device::Bindings& bindings, std::span<const std::byte> settings, std::string_view label, int views = 1);

  private:
    // The most features that the variant of a pass takes, with the one of the views of two eyes.
    static constexpr std::size_t kMostFeatures = 8;

    static void drawInto(graphics::Device& device, graphics::FrameComposer& composer, std::span<const gpu::Device::ColorAttachment> colors, const std::optional<gpu::Device::DepthStencilAttachment>& depth, int width, int height, gpu::Device::Pipeline pipeline, const gpu::Device::Bindings& bindings, std::span<const Uniforms> uniforms, std::string_view label, int views);
    [[nodiscard]] static std::uint64_t getKey(std::uint32_t number, gpu::Device::PixelFormat format, gpu::Device::ColorMask channels, int views, Layering layering, int outputs) noexcept;
    [[nodiscard]] static std::span<const std::string_view> addViews(std::span<const std::string_view> features, int views, std::array<std::string_view, kMostFeatures>& storage);
    [[nodiscard]] static gpu::Device::Blend getBlend(Layering layering) noexcept;

    static constexpr int kSettingsBlock = 0;
    static constexpr int kTurnBlock = 1;
};

} // namespace haylen::graphics3d
