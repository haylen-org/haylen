#pragma once

#include <array>

#include "haylen/graphics/Texture.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// How far the surfaces of a render world lie from the camera of one of its views, which the GPU simulates with, such as particles that bounce off what the view shows. `RenderWorld3D::requestSceneDepth` gives it, and the renderer draws it after the G-buffer of the first view on the screen that draws the world, or of its first view without one there, so a compute program of the next frame reads the frame before. Only the opaque and the masked surfaces that the view shows are in it.
class SceneDepth3D final {
  public:
    // Where the view saw from: the eye in the world, the axes of the camera in the world, to its right, up and backwards, and the scales of its projection along x and y with its shifts by depth, and its offsets along x and y with the two numbers that give the w of clip space from a depth, as `haylen/3d/view3d.glsl` of the shader library reads them.
    struct Sight {
        math::Vec3 eye{};
        std::array<math::Vec3, 3> axes{};
        std::array<float, 4> projection{};
        std::array<float, 4> offsets{};
    };

    // Whether a view drew the depth, which is false until the first one did, on a device that lacks what it needs and after the GPU device was lost, until a view draws again.
    [[nodiscard]] bool isDrawn() const noexcept;

    // The distances along the camera in meters in one channel of floats of the size of the view, with 0 where no surface drew. It reads without filtering.
    [[nodiscard]] const graphics::Texture& getTexture() const noexcept {
        return texture;
    }
    [[nodiscard]] const Sight& getSight() const noexcept {
        return sight;
    }

    // Keeps what a view drew, which the renderer does.
    void take(graphics::Texture drawn, const Sight& seen) noexcept;

    // Lets go of the image, once nothing asks for it.
    void clear() noexcept;

    // Moves the eye to an origin of the world that moved by the offset.
    void shiftOrigin(const math::DVec3& offset) noexcept;

  private:
    graphics::Texture texture;
    Sight sight;
};

} // namespace haylen::graphics3d
