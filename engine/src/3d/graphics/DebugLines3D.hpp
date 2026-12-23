#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/3d/graphics/DebugDraw3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/gpu/SurfaceTurn.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::graphics {
class Device;
class Shader;
struct FramePass;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// The lines of the debug drawings of the views of 3D in a frame, which the renderer gathers from the drawing of each view into one vertex buffer of one record for each line, sends to the GPU once, and draws over the destination of each view after its image through the program `debug3d`. The buffer only grows, so a frame that draws as many lines as one before allocates nothing.
class DebugLines3D final {
  public:
    // What the lines of a view draw with: the pass of its destination, the area that the view covers and the part it draws inside, in pixels of the destination, the matrices of the view without jitter, the pixels of the destination in a point of the screen, the depth image of the view or none, the numbers that turn its depths into distances, the lines of the display that the view covers with their parity, how the colors of the output are kept, and the layer of the eye whose depth the lines test in a depth of two eyes, or -1 for a depth of one view.
    struct Edge {
        const graphics::FramePass& pass;
        math::Rect2D area;
        math::Rect2D clip;
        math::Mat4 viewMatrix;
        math::Mat4 projection;
        float pixelsPerPoint = 1.0F;
        gpu::Device::Image depth{};
        ViewEffect3D::Reconstruction reconstruction{};
        float lines = 0.0F;
        float parity = 0.0F;
        math::Mat3 toOutput = math::Mat3::identity();
        bool encodes = true;
        gpu::Device::ColorMask channels = gpu::Device::ColorMask::All;
        int layer = -1;
    };

    // The share of its distance by which a surface may lie in front of a line without hiding it, so a line along a surface stays in sight.
    static constexpr float kDepthTolerance = 0.002F;

    // Forgets the lines of the frame before.
    void begin() noexcept;

    // Adds the lines of a view and returns the place of the first, which `draw` takes with their count.
    [[nodiscard]] std::size_t add(std::span<const DebugDraw3D::Line> lines);

    // Adds a band that tints the surfaces of a view from one distance along its camera to another one, such as a cascade of the shadows of a sun, and that draws as one line of the count of the view. A view that tests no depth draws nothing of it.
    void addBand(float nearest, float farthest, math::Color color);

    // Sends the lines of the frame to the GPU, growing the buffer when they outgrow it.
    void upload(graphics::Device& device);

    // Draws the lines of a view from their place over its destination, in the pass of the destination that is open.
    void draw(graphics::Device& device, graphics::Shader& shader, const Edge& edge, std::size_t first, std::size_t count) const;

  private:
    // The record of one line, which the vertex stage reads once for each instance: its ends, its color in sRGB bytes, and its thickness in points with `kPlainStyle`, `kTestedStyle` or `kBandStyle`, which keeps its two distances in the first two numbers of `from`.
    struct Record {
        std::array<float, 3> from{};
        std::array<float, 3> to{};
        std::uint32_t color = 0;
        std::array<float, 2> style{};
    };

    // The blocks of `debug3d`, whose rows `debug3d.glsl` describes.
    struct VertexBlock {
        std::array<float, 16> viewMatrix{};
        std::array<float, 16> projection{};
        std::array<float, 4> frame{};
        std::array<float, 4> turn{};
    };

    struct FragmentBlock {
        std::array<float, 4> settings{};
        std::array<float, 4> area{};
        std::array<float, 4> lines{};
        ViewEffect3D::Reconstruction reconstruction{};
        std::array<std::array<float, 4>, 3> toOutput{};
    };

    static constexpr gpu::SurfaceTurn::Matrix kIdentity{1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F};
    static constexpr int kFragmentBlock = 0;
    static constexpr int kVertexBlock = 1;
    static constexpr float kPlainStyle = 0.0F;
    static constexpr float kTestedStyle = 1.0F;
    static constexpr float kBandStyle = 2.0F;
    static constexpr std::size_t kDepthSlot = 0;
    static constexpr std::size_t kInitialCapacity = 1024;

    [[nodiscard]] gpu::Device::Pipeline getPipeline(graphics::Device& device, graphics::Shader& shader, const Edge& edge) const;

    std::vector<Record> records;
    graphics::Buffer buffer;
    std::size_t capacity = 0;
};

} // namespace haylen::graphics3d
