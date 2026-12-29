#pragma once

#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/nodes/ScreenPointers.hpp"

namespace haylen::nodes {

// Hands the pointers of the screen that the GUIs leave to the nodes behind them, through the views of 2D and 3D that the frames draw, and provides `ScreenPointers` for the renderers of plugins. It starts after the UI, whose layers the pointers join, and an app without the UI has no pointer of the screen to hand out.
class PointersPlugin final : public core::Plugin {
  public:
    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

  private:
    void settle(core::Engine& engine, const core::Plugin::StageContext& context);
    void endViews(core::Engine& engine, const core::Plugin::StageContext& context);

    ScreenPointers pointers;
    HaylenObject uiObject{};
};

} // namespace haylen::nodes
