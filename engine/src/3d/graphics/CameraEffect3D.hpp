#pragma once

#include <array>
#include <optional>

#include "haylen/3d/graphics/PostEffect3D.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics3d {

// The parts that the effects of the camera of `camera3d.glsl` share: the rows that place a pixel of a view in the whole image it draws a part of, the count of views that their passes draw, and the shader package that holds their programs.
class CameraEffect3D final {
  public:
    // The rows `place` and `view` of the blocks of `camera3d.glsl`.
    struct Rows {
        std::array<float, 4> place{};
        std::array<float, 4> view{};
    };

    [[nodiscard]] static Rows getRows(const PostEffect3D::Frame& frame) noexcept;

    // The count of views of the passes of an effect, one for each eye of the view, so a view of two eyes draws both at once into the layers of its images.
    [[nodiscard]] static int getViews(const PostEffect3D::Frame& frame) noexcept;

    // The pixels right and down that the frame moved the surfaces by in its G-buffer for the antialiasing, which the light of an effect of the lens no longer holds: what tells the projection that the frame drew through from the steady one of its eyes.
    [[nodiscard]] static math::Vec2 getJitter(const PostEffect3D::Frame& frame) noexcept;

    // Loads the package of the programs once and starts preparing them on the device.
    static graphics::Shader& loadShader(graphics::Device& device, const Shaders3D& shaders, std::optional<graphics::Shader>& shader);

    // The most pixels that a pass may read away from a pixel, the reach of a tile of a capture or the limit when the view bounds nothing.
    [[nodiscard]] static float bound(float pixels, int reach) noexcept;
};

} // namespace haylen::graphics3d
