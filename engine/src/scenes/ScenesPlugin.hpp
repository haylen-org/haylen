#pragma once

#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/SceneManager.hpp"
#include "scenes/EffectsService.hpp"
#include "scenes/SceneTypesService.hpp"
#include "scenes/ScenesService.hpp"
#include "scenes/ViewsService.hpp"

namespace haylen::scenes {

// The built-in plugin `haylen.scenes`, which owns the stack of scenes of an engine. The scenes on top take their fixed steps before the plugins and their updates after them, update once more before the late update of the plugins, and draw their world and their interface in each view of the frame before the plugins draw theirs, while a change asks for frames until it ends. C++ reaches the stack as the service `core::SceneManager`, and plugins of every language through `haylen.scenes.Scenes`, `haylen.scenes.SceneTypes` and `haylen.scenes.Effects`, while the frame reads its views through `haylen.scenes.Views`.
class ScenesPlugin final : public core::Plugin {
  public:
    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    void followChange(core::Engine& engine, const core::Plugin::StageContext& context);
    void stepScenes(core::Engine& engine, const core::Plugin::StageContext& context);
    void updateScenes(core::Engine& engine, const core::Plugin::StageContext& context);
    void lateUpdateScenes(core::Engine& engine, const core::Plugin::StageContext& context);
    void prepareViews(core::Engine& engine, const core::Plugin::StageContext& context);
    void renderScenes(core::Engine& engine, const core::Plugin::StageContext& context);
    void renderInterfaces(core::Engine& engine, const core::Plugin::StageContext& context);

  private:
    core::SceneManager manager;
    SceneTypesService typesService;
    ScenesService scenesService{manager, typesService};
    EffectsService effectsService{manager};
    ViewsService viewsService{manager};
    HaylenObject viewportObject{};
};

} // namespace haylen::scenes
