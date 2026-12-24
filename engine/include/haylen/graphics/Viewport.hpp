#pragma once

#include <string_view>

#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/viewport/ScalingPolicy.hpp"

namespace haylen::graphics {

// Maps the fixed design space onto the framebuffer, which the built-in plugin `haylen.viewport` keeps for the window of the app.
class Viewport final {
  public:
    static constexpr std::string_view kService = "haylen.graphics.Viewport";

    // Maps the design area onto a framebuffer, where a point of the screen covers the given pixels, which only `None` reads.
    void update(math::Vec2 framebuffer, math::Vec2 design, viewport::ScalingPolicy scaling, const math::Insets& safeInsetsPixels = {}, float pixelsPerPoint = 1.0F) noexcept;

    [[nodiscard]] math::Vec2 getFramebufferSize() const noexcept {
        return framebufferSize;
    }
    [[nodiscard]] math::Vec2 getDesignSize() const noexcept {
        return designSize;
    }
    [[nodiscard]] viewport::ScalingPolicy getScaling() const noexcept {
        return policy;
    }

    // Framebuffer region, in whole pixels, that receives the visible design rectangle.
    [[nodiscard]] const math::Rect2D& getPixelRect() const noexcept {
        return pixelRect;
    }

    // Region of design space that is visible on screen. It can exceed the design size with `Expand`, `FitWidth` and `None`.
    [[nodiscard]] const math::Rect2D& getVisibleRect() const noexcept {
        return visibleRect;
    }

    // Visible design region that is not covered by notches, rounded corners or system bars.
    [[nodiscard]] const math::Rect2D& getSafeRect() const noexcept {
        return safeRect;
    }

    [[nodiscard]] math::Vec2 getPixelsPerUnit() const noexcept;
    [[nodiscard]] math::Vec2 toDesign(math::Vec2 framebufferPoint) const noexcept;
    [[nodiscard]] math::Vec2 toFramebuffer(math::Vec2 designPoint) const noexcept;

  private:
    [[nodiscard]] static math::Rect2D centered(math::Vec2 container, math::Vec2 size) noexcept;
    [[nodiscard]] math::Vec2 getVisibleSize(math::Vec2 ratio, float scale) const noexcept;

    math::Vec2 framebufferSize{1920.0F, 1080.0F};
    math::Vec2 designSize{1920.0F, 1080.0F};
    viewport::ScalingPolicy policy = viewport::ScalingPolicy::Fit;
    math::Rect2D pixelRect{0.0F, 0.0F, 1920.0F, 1080.0F};
    math::Rect2D visibleRect{0.0F, 0.0F, 1920.0F, 1080.0F};
    math::Rect2D safeRect{0.0F, 0.0F, 1920.0F, 1080.0F};
};

} // namespace haylen::graphics
