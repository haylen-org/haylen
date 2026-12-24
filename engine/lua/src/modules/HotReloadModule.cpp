#include "modules/HotReloadModule.hpp"

#include "development/HotReloadBinding.hpp"
#include "development/ModuleHotReload.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/platform/HotReloadPlugin.hpp"

namespace haylen::lua::modules {

HotReloadModule::HotReloadModule() = default;

HotReloadModule::~HotReloadModule() = default;

void HotReloadModule::install(haylen::core::Engine& engine, lua_State* L) {
    development::HotReloadBinding::install(L);

    haylen::platform::HotReloadPlugin& plugin = engine.getService<haylen::platform::HotReloadPlugin>();
    if (plugin.isActive()) {
        reload = std::make_unique<development::ModuleHotReload>(L);
        plugin.setScripts(reload.get());
    }
}

development::ModuleGraph* HotReloadModule::getGraph() noexcept {
    return reload ? &reload->getGraph() : nullptr;
}

void HotReloadModule::stop(haylen::core::Engine& engine) {
    if (reload != nullptr) {
        engine.getService<haylen::platform::HotReloadPlugin>().setScripts(nullptr);
    }
}

} // namespace haylen::lua::modules
