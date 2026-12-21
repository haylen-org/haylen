#include "modules/NodesModule.hpp"

#include <memory>

#include "haylen/core/Engine.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/modules/AssetsModule.hpp"
#include "haylen/nodes/Prefab.hpp"
#include "nodes/NodesBinding.hpp"

namespace haylen::lua::modules {

void NodesModule::install(haylen::core::Engine& engine, lua_State* L) {
    lua::nodes::NodesBinding::install(L);

    // clang-format off
    AssetsModule& assets = engine.getService<ScriptPlugin>().getModule<AssetsModule>();
    assets.addPusher<std::shared_ptr<haylen::nodes::Prefab>>("prefab", [](lua_State* state, const std::shared_ptr<haylen::nodes::Prefab>& asset) {
        lua::nodes::NodesBinding::pushPrefab(state, asset);
    });
    // clang-format on
}

} // namespace haylen::lua::modules
