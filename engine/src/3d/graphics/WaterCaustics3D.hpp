#pragma once

#include <array>
#include <cstddef>
#include <optional>

#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// The caustics of a `Water3D`, the net of bright lines that its waves draw on what lies under it: a square picture that repeats, drawn anew in every frame by a grid whose cells the ripples of the water push together and apart. The ripples are its own, small ones that repeat with the square, and never the waves that show.
class WaterCaustics3D final {
  public:
    // The most light that the picture holds, as a multiple of the light that comes in.
    static constexpr float kScale = 8.0F;

    // The picture holds so many texels along a side of a square of so many meters.
    WaterCaustics3D(graphics::Device& device, graphics::Shader waterShader, int side, float area);

    // Whether the picture holds the time in seconds already.
    [[nodiscard]] bool holds(double time) const noexcept;

    // Draws the picture for a time in seconds, inside a step of the render graph.
    void draw(graphics::Device& device, graphics::FrameComposer& composer, double time);

    [[nodiscard]] const graphics::Texture& getPicture() const {
        return target.getTexture();
    }

    // How far the zero of a world whose origin lies there stands inside a square, as a share of it.
    [[nodiscard]] math::Vec2 getOffset(const math::DVec3& origin) const noexcept;

  private:
    struct VertexBlock {
        std::array<float, 40> ripples{};
        std::array<float, 4> grid{};
    };

    // The whole waves of each ripple in the square along both axes, which lean every way so the net shows no direction.
    static constexpr std::array<std::array<float, 2>, 10> kRipples{{{3.0F, 1.0F}, {-1.0F, 3.0F}, {2.0F, -4.0F}, {4.0F, 3.0F}, {-5.0F, 1.0F}, {1.0F, 5.0F}, {5.0F, -3.0F}, {-3.0F, -5.0F}, {6.0F, 2.0F}, {-2.0F, 6.0F}}};

    // How much each ripple bends the light, as the most that it pushes two neighbors together, with which the lines fold over in many places and leave dark cells between them.
    static constexpr float kFold = 0.42F;

    // The cells of the grid along a side of the square and those that it goes on past each edge, more than all ripples together bend the light.
    static constexpr int kCells = 80;
    static constexpr int kMargin = 12;

    [[nodiscard]] gpu::Device::Pipeline getPipeline(graphics::Device& device);

    graphics::Shader shader;
    graphics::RenderTarget target;
    int size = 0;
    double length = 1.0;
    VertexBlock block;
    std::optional<double> drawn;
};

} // namespace haylen::graphics3d
