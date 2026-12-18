#pragma once

#include "haylen/core/EasingRegistry.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/TweenManager.hpp"
#include "plugins/EasingsService.hpp"
#include "plugins/TweensService.hpp"

namespace haylen::plugins {

// The built-in plugin `haylen.tweens`, which owns the tweens and the easing curves of an engine. It follows the reduced motion of the system and asks an app that redraws on change for its frames while a tween plays in the stage `haylen.stage.platform`, and advances the tweens in the stages `haylen.stage.fixedUpdate` and `haylen.stage.update`, right after the timers. C++ reaches them as the services `core::TweenManager` and `core::EasingRegistry`, and plugins of every language through `haylen.tweens.Tweens` and `haylen.tweens.Easings`.
class TweensPlugin final : public core::Plugin {
  public:
    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    void followSystem(core::Engine& engine, const core::Plugin::StageContext& context);
    void stepTweens(core::Engine& engine, const core::Plugin::StageContext& context);
    void updateTweens(core::Engine& engine, const core::Plugin::StageContext& context);

  private:
    core::TweenManager manager;
    core::EasingRegistry curves;
    TweensService tweensService{manager, curves};
    EasingsService easingsService{curves};
};

} // namespace haylen::plugins
