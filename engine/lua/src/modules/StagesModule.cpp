#include "modules/StagesModule.hpp"

#include <utility>

#include "core/ScriptedStageHook.hpp"
#include "core/StagesBinding.hpp"

namespace haylen::lua::modules {

StagesModule::StagesModule() = default;

StagesModule::~StagesModule() = default;

void StagesModule::install(haylen::core::Engine&, lua_State* L) {
    lua::core::StagesBinding::install(L);
}

// The hooks leave their stages before the Lua state closes, so no stage calls a function of a closed state.
void StagesModule::stop(haylen::core::Engine&) {
    for (const std::shared_ptr<core::ScriptedStageHook>& hook : std::exchange(hooks, {})) {
        hook->disconnect();
    }
}

// The hooks that left on their own leave the list whenever another joins it.
void StagesModule::add(std::shared_ptr<core::ScriptedStageHook> hook) {
    std::erase_if(hooks, [](const std::shared_ptr<core::ScriptedStageHook>& held) { return !held->isConnected(); });
    hooks.push_back(std::move(hook));
}

} // namespace haylen::lua::modules
