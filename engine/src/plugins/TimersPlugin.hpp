#pragma once

#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/TimerScheduler.hpp"
#include "plugins/TimersService.hpp"

namespace haylen::plugins {

// The built-in plugin `haylen.timers`, which owns the timers of an engine. It counts the time of every frame in the stage `haylen.stage.platform`, asks an app that redraws on change for the frame that fires a timer, and fires the timers in the stage `haylen.stage.update` before the plugins and the scenes update. C++ reaches the scheduler as the service `core::TimerScheduler`, and plugins of every language reach the timers through `haylen.timers.Timers`.
class TimersPlugin final : public core::Plugin {
  public:
    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    void countTime(core::Engine& engine, const core::Plugin::StageContext& context);
    void fireTimers(core::Engine& engine, const core::Plugin::StageContext& context);

  private:
    core::TimerScheduler scheduler;
    TimersService service{scheduler};
};

} // namespace haylen::plugins
