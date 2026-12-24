#include "development/ExecutionBudgetPlugin.hpp"

#include <limits>
#include <memory>

#include "development/ExecutionBudget.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/lua/ScriptPlugin.hpp"

namespace haylen::lua::development {

void ExecutionBudgetPlugin::define(haylen::core::PluginDefinition& definition) {
    definition.setId("haylen.lua.execution-budget");
    definition.setName("Lua execution budget");
    definition.provide(*this);
}

// The app stops its scenes and autoloads before the plugins stop, so the budget gives the code that stops the app its whole time and room in memory once the stop begins, before every listener of the app hears it.
void ExecutionBudgetPlugin::start(haylen::core::Engine& engine) {
    const std::shared_ptr<ExecutionBudget> budget = engine.getService<lua::ScriptPlugin>().getBudget();
    if (budget == nullptr) {
        return;
    }

    engine.addEntryObserver(budget);

    // clang-format off
    stopping = haylen::core::ScopedConnection(engine.getEvents().on<haylen::core::Engine::AppStopping>([budget](const haylen::core::Engine::AppStopping&, haylen::core::EventBus::Event&) {
        budget->finishApp();
    }, {.priority = std::numeric_limits<int>::max()}));
    // clang-format on
}

void ExecutionBudgetPlugin::stop(haylen::core::Engine&) {
    stopping.disconnect();
}

} // namespace haylen::lua::development
