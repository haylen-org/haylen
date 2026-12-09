#pragma once

#include <array>
#include <cstddef>

#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/SurfaceTurn.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Rect.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
class Shader;
struct FramePass;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// The outlines of the mesh instances of one view in a frame: their styles, the part of the view they reach, the mask that the renderer draws the outlined instances into through the pass `outline` of the surface contract, at the samples of the view, the search along the rows of the mask, and the edge that the view draws over its destination after its image, in the style of the nearest instance at its width, fading over one pixel at its outer side and meeting the smoothed edge of the instance at its inner side. A view without outlines makes none of its images, and a frame that draws the outlines of the frame before allocates nothing.
class Outline3D final {
  public:
    // The most different outlines that one view draws in a frame, which the mask tells apart in the bits of one channel.
    static constexpr std::size_t kMaxStyles = 16;
    static constexpr gpu::Device::PixelFormat kMaskFormat = gpu::Device::PixelFormat::Rgba8;

    // The share of its distance by which a surface of the G-buffer may lie in front of an outlined surface without hiding it, so the surface itself, which the G-buffer holds too, stays in sight.
    static constexpr float kDepthTolerance = 0.01F;

    // What the edge of a view draws with: the pass of its destination, the area that the view covers and the part it draws inside, in pixels of the destination, whether the rows of images run from the bottom, the pixels of the view in a point of the screen, the lines of the display that the view covers with their parity, and how the colors of the output are kept.
    struct Edge {
        const graphics::FramePass& pass;
        math::Rect area;
        math::Rect clip;
        bool rowsFromBottom = false;
        float pixelsPerPoint = 1.0F;
        float lines = 0.0F;
        float parity = 0.0F;
        math::Mat3 toOutput = math::Mat3::identity();
        bool encodes = true;
        gpu::Device::ColorMask channels = gpu::Device::ColorMask::All;
    };

    // Forgets the styles and the part of the view of the frame before.
    void begin() noexcept;

    // Returns the style of the outline among those of the frame, from 0 to 1, which the mask keeps, adding it when the frame has none like it. Throws `std::invalid_argument` past `kMaxStyles` different outlines.
    [[nodiscard]] float addStyle(const RenderWorld3D::Outline& outline);

    // Adds a rectangle of the view in pixels from its top-left corner that outlined surfaces reach.
    void addBounds(const math::Rect& pixels) noexcept;

    [[nodiscard]] bool isEmpty() const noexcept {
        return count == 0;
    }

    // The widest outline of the frame in points of the screen.
    [[nodiscard]] float getWidestWidth() const noexcept;

    // Keeps the mask, its samples, its depth and the image of the search at the size of the view, made again only when the view changes its size or samples.
    void prepare(graphics::Device& device, int viewWidth, int viewHeight, int viewSamples, gpu::Device::PixelFormat depthFormat);

    // Lets go of the images, once the view draws no outline.
    void release() noexcept;

    [[nodiscard]] int getSamples() const noexcept {
        return samples;
    }

    // The attachments of the pass that draws the mask: its image of the samples of the view, which resolves into the mask, and a depth that lives for the pass alone, so the nearest outlined surface of each sample wins.
    [[nodiscard]] gpu::Device::ColorAttachment getMaskAttachment() const noexcept;
    [[nodiscard]] gpu::Device::DepthStencilAttachment getDepthAttachment(float clearDepth) const noexcept;

    // Searches the rows of the mask within the radius of the widest outline in pixels of the view, inside the part of the view that the outlines reach.
    void search(graphics::Device& device, graphics::FrameComposer& composer, graphics::Shader& shader, float pixelsPerPoint) const;

    // Draws the outlines over the destination of the view, in the pass of the destination that is open, and returns whether any part of them lies inside its clip.
    bool drawEdge(graphics::Device& device, graphics::Shader& shader, const Edge& edge) const;

  private:
    // The block of `outline3d_search`, whose row `outline3d.glsl` describes.
    struct SearchBlock {
        std::array<float, 4> settings{};
    };

    // The block of `outline3d_edge`, whose rows `outline3d.glsl` describes, two for each style.
    struct EdgeBlock {
        std::array<float, 4> settings{};
        std::array<float, 4> area{};
        std::array<float, 4> lines{};
        std::array<std::array<float, 4>, kMaxStyles * 2> styles{};
    };

    static constexpr gpu::SurfaceTurn::Matrix kIdentity{1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F};
    static constexpr int kSettingsBlock = 0;
    static constexpr int kTurnBlock = 1;
    static constexpr std::size_t kSearchSlot = 0;
    static constexpr std::size_t kMaskSlot = 1;

    // The radius of the search in pixels of the view: the widest outline and one pixel for its fade.
    [[nodiscard]] int getRadius(float pixelsPerPoint) const noexcept;
    [[nodiscard]] gpu::Device::Pipeline getEdgePipeline(graphics::Device& device, graphics::Shader& shader, const Edge& edge) const;

    std::array<RenderWorld3D::Outline, kMaxStyles> styles{};
    std::size_t count = 0;
    math::Rect bounds{};
    bool bounded = false;
    graphics::GpuObject<gpu::Device::Image> mask;
    graphics::GpuObject<gpu::Device::Image> maskSamples;
    graphics::GpuObject<gpu::Device::Image> depth;
    graphics::GpuObject<gpu::Device::Image> found;
    int width = 0;
    int height = 0;
    int samples = 0;
};

} // namespace haylen::graphics3d
