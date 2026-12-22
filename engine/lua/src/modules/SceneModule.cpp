#include "modules/SceneModule.hpp"

#include <algorithm>
#include <utility>

#include "core/SceneBinding.hpp"

namespace haylen::lua::modules {

void SceneModule::install(haylen::core::Engine&, lua_State* L) {
    lua::core::SceneBinding::install(L);
}

void SceneModule::stop(haylen::core::Engine&) {
    for (const std::shared_ptr<lua::core::ScriptedEffectFactory>& factory : effects) {
        factory->disconnect();
    }

    effects.clear();
    pruneAt = kFirstPrune;
}

void SceneModule::keep(std::shared_ptr<lua::core::ScriptedEffectFactory> factory) {
    if (effects.size() >= pruneAt) {
        std::erase_if(effects, [](const std::shared_ptr<lua::core::ScriptedEffectFactory>& entry) { return !entry->isConnected(); });
        pruneAt = std::max(kFirstPrune, effects.size() * 2);
    }

    effects.push_back(std::move(factory));
}

} // namespace haylen::lua::modules
