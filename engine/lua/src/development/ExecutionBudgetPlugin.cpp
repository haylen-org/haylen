#include "development/ExecutionBudgetPlugin.hpp"

#include <limits>

#include "development/Development.hpp"
#include "development/ExecutionBudget.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/platform/DevelopmentSession.hpp"

namespace haylen::lua::development {

void ExecutionBudgetPlugin::define(haylen::core::PluginDefinition& definition) {
    definition.setId("haylen.lua.execution-budget");
    definition.setName("Lua execution budget");
    definition.provide(*this);
}

// The app stops its scenes and autoloads before the plugins stop, so the budget gives the code that stops the app its whole time and room in memory once the stop begins, before every listener of the app hears it.
void ExecutionBudgetPlugin::start(haylen::core::Engine& engine) {
    session = engine.getDevelopmentSession();
    if (session == nullptr) {
        return;
    }

    engine.setEntryObserver(&lua::development::Development::of(*session).getExecutionBudget());

    // clang-format off
    stopping = haylen::core::ScopedConnection(engine.getEvents().on<haylen::core::Engine::AppStopping>([this](const haylen::core::Engine::AppStopping&, haylen::core::EventBus::Event&) {
        lua::development::Development::of(*session).getExecutionBudget().finishApp();
    }, {.priority = std::numeric_limits<int>::max()}));
    // clang-format on
}

void ExecutionBudgetPlugin::stop(haylen::core::Engine&) {
    stopping.disconnect();
}

} // namespace haylen::lua::development
