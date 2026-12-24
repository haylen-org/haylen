#pragma once

#include <array>
#include <cstddef>
#include <optional>

#include "3d/graphics/SurfaceMask3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/SurfaceTurn.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
class Shader;
struct FramePass;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// The outlines of the mesh instances of one view in a frame: their styles, the part of the view they reach, the mask that the renderer draws the outlined instances into, the search along the rows of the mask, and the edge that the view draws over its destination after its image, in the style of the nearest instance at its width, fading over one pixel at its outer side and meeting the smoothed edge of the instance at its inner side. A view without outlines makes none of its images, and a frame that draws the outlines of the frame before allocates nothing.
class Outline3D final {
  public:
    // The most different outlines that one view draws in a frame, which the mask tells apart in the bits of one channel.
    static constexpr std::size_t kMaxStyles = 16;

    // The share of its distance by which a surface of the G-buffer may lie in front of an outlined surface without hiding it, so the surface itself, which the G-buffer holds too, stays in sight.
    static constexpr float kDepthTolerance = 0.01F;

    // What the edge of a view draws with: the pass of its destination, the area that the view covers and the part it draws inside, in pixels of the destination, the pixels of the view in a point of the screen, the lines of the display that the view covers with their parity, how the colors of the output are kept, the seconds that the pulses of the outlines follow, or none where they hold still, and the layer of the eye whose outline it draws from images of two eyes, or -1 for images of one view.
    struct Edge {
        const graphics::FramePass& pass;
        math::Rect2D area;
        math::Rect2D clip;
        float pixelsPerPoint = 1.0F;
        float lines = 0.0F;
        float parity = 0.0F;
        math::Mat3 toOutput = math::Mat3::identity();
        bool encodes = true;
        gpu::Device::ColorMask channels = gpu::Device::ColorMask::All;
        std::optional<double> seconds{};
        int layer = -1;
    };

    // Forgets the styles and the part of the view of the frame before.
    void begin() noexcept;

    // Returns the style of the outline among those of the frame, from 0 to 1, which the mask keeps, adding it when the frame has none like it. Throws `std::invalid_argument` past `kMaxStyles` different outlines.
    [[nodiscard]] float addStyle(const RenderWorld3D::Outline& outline);

    // Adds a rectangle of the view in pixels from its top-left corner that outlined surfaces reach.
    void addBounds(const math::Rect2D& pixels) noexcept;

    // Adds the part of the view that the outlines of the other eye of a pair reach, whose outlines this one draws with its own in a pass of two views.
    void addBounds(const Outline3D& other) noexcept;

    [[nodiscard]] bool isEmpty() const noexcept {
        return count == 0;
    }

    // The farthest that an outline of the frame and its glow reach in points of the screen.
    [[nodiscard]] float getWidestReach() const noexcept;

    // Whether an outline of the frame pulses, so an app that redraws on change keeps drawing.
    [[nodiscard]] bool isPulsing() const noexcept;

    // Keeps the mask and the image of the search at the size of the view, with a layer for each eye of a view of two eyes, made again only when the view changes its size, samples or layers.
    void prepare(graphics::Device& device, int viewWidth, int viewHeight, int viewSamples, int viewLayers, gpu::Device::PixelFormat depthFormat);

    // Lets go of the images, once the view draws no outline.
    void release() noexcept;

    [[nodiscard]] const SurfaceMask3D& getMask() const noexcept {
        return mask;
    }

    // Searches the rows of the mask within the radius of the widest outline in pixels of the view, inside the part of the view that the outlines reach, in a pass of two views for a mask of two eyes.
    void search(graphics::Device& device, graphics::FrameComposer& composer, graphics::Shader& shader, float pixelsPerPoint) const;

    // Draws the outlines over the destination of the view, in the pass of the destination that is open, and returns whether any part of them lies inside its clip.
    bool drawEdge(graphics::Device& device, graphics::Shader& shader, const Edge& edge) const;

  private:
    // The block of `outline3d_search`, whose row `outline3d.glsl` describes.
    struct SearchBlock {
        std::array<float, 4> settings{};
    };

    // The block of `outline3d_edge`, whose rows `outline3d.glsl` describes, three for each style.
    struct EdgeBlock {
        std::array<float, 4> settings{};
        std::array<float, 4> area{};
        std::array<float, 4> lines{};
        std::array<std::array<float, 4>, kMaxStyles * 3> styles{};
    };

    static constexpr gpu::SurfaceTurn::Matrix kIdentity{1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F};

    // The light of an outline that pulses goes from 1 down to twice this share less 1 and back.
    static constexpr float kPulseMiddle = 0.625F;
    static constexpr int kSettingsBlock = 0;
    static constexpr int kTurnBlock = 1;
    static constexpr std::size_t kSearchSlot = 0;
    static constexpr std::size_t kMaskSlot = 1;

    [[nodiscard]] static std::array<float, 4> encodeColor(const Edge& edge, const math::Color& color) noexcept;

    // The radius of the search in pixels of the view: the widest outline with its glow and one pixel for its fade.
    [[nodiscard]] int getRadius(float pixelsPerPoint) const noexcept;
    [[nodiscard]] gpu::Device::Pipeline getEdgePipeline(graphics::Device& device, graphics::Shader& shader, const Edge& edge) const;

    std::array<RenderWorld3D::Outline, kMaxStyles> styles{};
    std::size_t count = 0;
    math::Rect2D bounds{};
    bool bounded = false;
    SurfaceMask3D mask;
    graphics::GpuObject<gpu::Device::Image> found;
    int width = 0;
    int height = 0;
    int layers = 0;
};

} // namespace haylen::graphics3d
