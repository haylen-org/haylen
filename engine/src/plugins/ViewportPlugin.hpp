#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/viewport/ScalingPolicy.hpp"
#include "plugins/ViewportService.hpp"

namespace haylen::plugins {

// The built-in plugin `haylen.viewport`, which maps the design space of the app onto its window: the scaling and design size of the app, the shape and orientation of the window, its safe area from `haylen.platform.SafeArea` and the size an app without a window lays out at. It maps again at the start of every frame in the stage `haylen.stage.platform`, shows the turn screen of `haylen.platform.TurnScreen` while a window of the other shape fills the screen, and publishes `Engine::WindowSafeAreaChanged` when the safe rectangle moves. C++ reads the mapping as the service `graphics::Viewport`, and plugins of every language reach it through `haylen.viewport.Viewport`.
class ViewportPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.viewport.Mapping";

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    void mapFrame(core::Engine& engine, const core::Plugin::StageContext& context);

    // Maps the viewport again at once, which the engine asks for when the safe area simulation changes or the window attaches, so the app reads the new mapping before the next frame.
    void remap();

    void setScaling(viewport::ScalingPolicy value);

    // Takes a size with a positive width and height, which the service of the contract checks.
    void setDesignSize(math::Vec2 value);

    [[nodiscard]] const graphics::Viewport& getMapping() const noexcept {
        return mapping;
    }

  private:
    // Maps the framebuffer and returns whether the window has the other shape than the orientation of the app.
    bool map(math::Vec2 framebuffer);
    [[nodiscard]] math::Vec2 getFramebufferSize() const noexcept;
    [[nodiscard]] math::Vec2 getOrientedDesignSize(math::Vec2 framebuffer) const noexcept;
    [[nodiscard]] bool isWindowOfOtherShape(math::Vec2 framebuffer) const;
    void showTurnScreen(bool value);

    core::Engine* engine = nullptr;
    graphics::Viewport mapping;
    viewport::ScalingPolicy scaling = viewport::ScalingPolicy::Fit;
    math::Vec2 designSize;
    HaylenObject safeAreaObject{};
    HaylenObject turnScreenObject{};
    bool turnScreenShown = false;
    ViewportService service{*this};
};

} // namespace haylen::plugins
