#pragma once

#include <optional>

#include "haylen/2d/graphics/DrawOrder2D.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

class Camera2D;
class Renderer2D;

// A layer that scrolls at its own rate as the camera moves, which suggests depth. It draws a texture that can repeat on each axis to fill the view, scrolls by itself over time and stops following the camera while the camera is outside its limits. The offset also moves anything else, such as a static batch, with the layer.
class Parallax2D final {
  public:
    static constexpr int kMaxCopies = 65536;

    graphics::Texture texture;

    // The part of the texture to draw, or the whole texture when empty.
    math::Rect2D source{};

    // Where the layer sits in the world while the camera shows the world origin.
    math::Vec2 position{};

    // The drawn size of one copy, or the size of the source when zero.
    math::Vec2 size{};

    // How much the layer follows the world on each axis: 1 moves with the world, 0 stays still on the screen and values between look farther away.
    math::Vec2 scrollScale{1.0F, 1.0F};
    bool repeatX = false;
    bool repeatY = false;

    // The distance between copies, or the drawn size when zero.
    math::Vec2 repeatSize{};

    // World units per second the layer scrolls by itself.
    math::Vec2 autoscroll{};

    // The camera positions, in world units, where the layer scrolls. Outside them the layer stays as it was at the edge.
    std::optional<math::Rect2D> limits;
    math::Color color = math::Color::white();

    void update(float deltaSeconds) noexcept;

    // Returns how far the layer is moved from where the world would put it, in world units.
    [[nodiscard]] math::Vec2 getOffset(const Camera2D& camera) const noexcept;

    // Returns the distance the layer scrolled by itself.
    [[nodiscard]] math::Vec2 getScrolled() const noexcept;

    // Draws the texture at the offset position in the active canvas, repeated over the part of the world the canvas shows on the axes that repeat. A position or offset that is not finite, or copies so small that more than `kMaxCopies` of them would fill the view, throw `std::invalid_argument`.
    void draw(Renderer2D& renderer, const Camera2D& camera, const DrawOrder2D& order = {}) const;

  private:
    // Returns the first copy at or before the start of the visible range, on a grid of the step anchored at the origin.
    [[nodiscard]] static float firstCopy(float start, double origin, float step) noexcept;

    // Returns how far the layer moves with the camera.
    [[nodiscard]] math::Vec2 getFollowed(const Camera2D& camera) const noexcept;

    // The distance grows for as long as the app runs, so it keeps the steps of a slow scroll after days.
    double scrolledX = 0.0;
    double scrolledY = 0.0;
};

} // namespace haylen::graphics2d
