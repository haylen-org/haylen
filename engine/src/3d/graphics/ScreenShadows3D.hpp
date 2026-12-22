#pragma once

#include <array>
#include <cstdint>
#include <optional>

#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
class Shader;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// The stencil volumes and planar shadows of the lights of a 3D view, through the programs of `screenshadows3d.glsl`. Each light marks the pixels in its shadow in the stencil of an image of the view, the volumes against the depth of the G-buffer that the image takes in a copy, and then writes 0 into its channel of the occlusion image of the view wherever the stencil marks a pixel, so its lit surfaces hold back its direct light there. A view keeps its image while its size holds.
class ScreenShadows3D final {
  public:
    // What the shadows of a view read and write: the size of the view, the depth image of its G-buffer with the depth it holds where no surface drew, the numbers that place its pixels in the space of its camera and its occlusion image.
    struct Target {
        int width = 0;
        int height = 0;
        gpu::Device::Image depth{};
        float farDepth = 1.0F;
        ViewEffect3D::Reconstruction reconstruction{};
        gpu::Device::Image occlusion{};
    };

    // The block of the vertex stage of the volumes, whose rows `screenshadows3d.glsl` describes.
    struct VolumeBlock {
        std::array<float, 16> viewProjection{};
        std::array<float, 16> model{};
        std::array<float, 4> light{};
        std::array<float, 4> depthRow{};
        std::array<float, 4> clipDepth{};
        std::array<float, 4> settings{};
    };

    // The slots of the blocks of the volumes: the block of the vertex stage and, with logarithmic depth, the numbers of that depth in the fragment stage.
    static constexpr int kVolumeBlock = 1;
    static constexpr int kVolumeDepthBlock = 0;

    // The format of the stencil image on the device: a float depth with stencil, or 24 bits of depth with stencil, or none on a device that draws neither.
    [[nodiscard]] static std::optional<gpu::Device::PixelFormat> findFormat(const gpu::Device::Capabilities& capabilities) noexcept;

    // The matrix that flattens every point onto the plane along the line from the light, a position with a w of 1 or, with a w of 0, the direction toward a light that lies infinitely far away.
    [[nodiscard]] static math::Mat4 getFlattening(const math::Plane3D& plane, math::Vec4 light) noexcept;

    void prepare(graphics::Device& device, int viewWidth, int viewHeight, gpu::Device::PixelFormat stencilFormat);

    // Lets go of the image, once the view casts no such shadows.
    void release() noexcept;

    // Writes 1 into the channels of the occlusion image, which the shadows then lower.
    void fill(graphics::Device& device, graphics::FrameComposer& composer, graphics::Shader& shader, const Target& target, gpu::Device::ColorMask channels) const;

    // Copies the depth of the G-buffer into the image, which the volumes then test against.
    void copyDepth(graphics::Device& device, graphics::FrameComposer& composer, graphics::Shader& shader, const Target& target) const;

    // The attachment of the pass that marks the shadows of one light, with the depth of the copy and a stencil that starts at 0.
    [[nodiscard]] gpu::Device::DepthStencilAttachment getMarkAttachment() const noexcept;

    // The pipeline of the volumes, which count up where a back face lies behind the surface of a pixel and down where a front face does, so the count of a pixel inside a volume is not 0.
    [[nodiscard]] gpu::Device::Pipeline getVolumePipeline(graphics::Device& device, graphics::Shader& shader, bool logarithmicDepth, bool reversedDepth) const;

    // Writes 0 into the channel of the occlusion image wherever the stencil marks a pixel, and with a plane in the space of the camera, as the four numbers of its equation, only where the pixel shows that plane.
    void apply(graphics::Device& device, graphics::FrameComposer& composer, graphics::Shader& shader, const Target& target, gpu::Device::ColorMask channel, const std::optional<std::array<float, 4>>& plane) const;

  private:
    // The block of the program `screenshadows3d`, whose rows `screenshadows3d.glsl` describes.
    struct MarkBlock {
        ViewEffect3D::Reconstruction reconstruction{};
        std::array<float, 4> plane{};
        std::array<float, 4> settings{};
    };

    // The pipelines live with the shader under the kind of their program, the channels they write and the format of the image.
    enum class Kind : std::uint8_t {
        Fill,
        Depth,
        Apply,
        Volume,
    };

    static constexpr int kSettingsBlock = 0;
    static constexpr int kTurnBlock = 1;
    static constexpr int kDepthSlot = 0;
    static constexpr int kNormalOffset = 12;
    static constexpr std::uint64_t kPipelineKey = 1ULL << 44U;

    [[nodiscard]] std::uint64_t getKey(Kind kind, std::uint64_t detail) const noexcept;
    [[nodiscard]] gpu::Device::Pipeline getDepthPipeline(graphics::Device& device, graphics::Shader& shader) const;
    [[nodiscard]] gpu::Device::Pipeline getApplyPipeline(graphics::Device& device, graphics::Shader& shader, gpu::Device::ColorMask channel) const;
    void drawScreen(graphics::Device& device, gpu::Device::Pipeline pipeline, const Target& target, const MarkBlock* block) const;

    graphics::GpuObject<gpu::Device::Image> image;
    gpu::Device::PixelFormat format = gpu::Device::PixelFormat::Depth32FloatStencil8;
    int width = 0;
    int height = 0;
};

} // namespace haylen::graphics3d
