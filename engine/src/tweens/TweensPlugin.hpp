#pragma once

#include "haylen/core/EasingRegistry.hpp"
#include "haylen/core/InterpolatorRegistry.hpp"
#include "haylen/core/MotionRegistry.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/TweenManager.hpp"
#include "tweens/EasingsService.hpp"
#include "tweens/InterpolatorsService.hpp"
#include "tweens/MotionsService.hpp"
#include "tweens/TweensService.hpp"

namespace haylen::tweens {

// The built-in plugin `haylen.tweens`, which owns the tweens, the easing curves, the interpolators and the motions of an engine. It follows the reduced motion of the system and asks an app that redraws on change for its frames while a tween plays in the stage `haylen.stage.platform`, and advances the tweens in the stages `haylen.stage.fixedUpdate` and `haylen.stage.update`, right after the timers. C++ reaches them as the services `core::TweenManager`, `core::EasingRegistry`, `core::InterpolatorRegistry` and `core::MotionRegistry`, and plugins of every language through `haylen.tweens.Tweens`, `haylen.tweens.Easings`, `haylen.tweens.Interpolators` and `haylen.tweens.Motions`.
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
    core::InterpolatorRegistry interpolators;
    core::MotionRegistry motions;
    TweensService tweensService{manager, curves, interpolators, motions};
    EasingsService easingsService{curves};
    InterpolatorsService interpolatorsService{interpolators};
    MotionsService motionsService{motions};
};

} // namespace haylen::tweens
