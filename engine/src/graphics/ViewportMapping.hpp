#pragma once

#include "haylen/graphics/Viewport.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::core {
class Engine;
struct EngineState;
} // namespace haylen::core

namespace haylen::graphics {

// Maps the design space of one engine onto its window: the scaling and design size of the app, the shape and orientation of the window, its safe area and the size an app without a window lays out at.
class ViewportMapping final {
  public:
    // Maps the viewport for the window that the engine starts with.
    ViewportMapping(core::Engine& owner, core::EngineState& engineState);

    // Maps the viewport again after the window, the safe area or the design changed, and moves the input with it.
    void remap();

    void setScaling(Viewport::ScalingPolicy value);
    void setDesignSize(math::Vec2 value);

    // Whether the window has pixels, which a canvas that its page hides lacks.
    [[nodiscard]] bool hasWindowArea() const noexcept;

  private:
    [[nodiscard]] math::Vec2 getFramebufferSize() const noexcept;
    [[nodiscard]] math::Vec2 getOrientedDesignSize(math::Vec2 framebuffer) const noexcept;
    [[nodiscard]] bool isWindowOfOtherShape(math::Vec2 framebuffer) const;

    core::Engine& engine;
    core::EngineState& state;
};

} // namespace haylen::graphics
