#pragma once

#include <array>
#include <optional>

#include "haylen/3d/graphics/SceneDepth3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/Mat4.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
} // namespace haylen::graphics

namespace haylen::graphics3d {

class Shaders3D;

// Draws the depth of a view as the distances that a `SceneDepth3D` holds, in one pass that covers an image of the size of the view.
class SceneDepthPass3D final {
  public:
    // What a view hands the pass once its G-buffer drew: the depth of its G-buffer, whose first layer is the first eye of a view that draws two eyes at once, the depth where no surface drew, its view matrix and the numbers that turn its depths into distances.
    struct Request {
        graphics::FrameComposer& composer;
        const Shaders3D& shaders;
        SceneDepth3D& target;
        gpu::Device::Image depth;
        bool layered = false;
        float farDepth = 0.0F;
        const math::Mat4& viewMatrix;
        ViewEffect3D::Reconstruction reconstruction;
    };

    static constexpr gpu::Device::PixelFormat kFormat = gpu::Device::PixelFormat::R32Float;

    explicit SceneDepthPass3D(graphics::Device& graphics) noexcept;

    void draw(const Request& request);

  private:
    // The block of `scenedepth3d`, laid out under the std140 rules, whose first row holds the depth of an empty pixel.
    struct Block {
        std::array<float, 4> empty{};
        ViewEffect3D::Reconstruction reconstruction;
    };

    // The view matrix turns the world into the space of the camera and then moves it, so the eye is where the turn undoes the move.
    [[nodiscard]] static SceneDepth3D::Sight getSight(const math::Mat4& viewMatrix, const ViewEffect3D::Reconstruction& reconstruction) noexcept;

    graphics::Device& device;
    std::optional<graphics::Shader> shader;
};

} // namespace haylen::graphics3d
