#include "modules/HotReloadModule.hpp"

#include "development/HotReloadBinding.hpp"
#include "development/ModuleHotReload.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/plugins/HotReloadPlugin.hpp"

namespace haylen::lua::modules {

HotReloadModule::HotReloadModule() = default;

HotReloadModule::~HotReloadModule() = default;

void HotReloadModule::install(haylen::core::Engine& engine, lua_State* L) {
    development::HotReloadBinding::install(L);

    haylen::plugins::HotReloadPlugin& plugin = engine.getService<haylen::plugins::HotReloadPlugin>();
    if (plugin.isActive()) {
        reload = std::make_unique<development::ModuleHotReload>(L);
        plugin.setScripts(reload.get());
    }
}

development::ModuleGraph* HotReloadModule::getGraph() noexcept {
    return reload ? &reload->getGraph() : nullptr;
}

void HotReloadModule::stop(haylen::core::Engine& engine) {
    engine.getService<haylen::plugins::HotReloadPlugin>().setScripts(nullptr);
}

} // namespace haylen::lua::modules
