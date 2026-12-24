#include "haylen/lua/modules/Navigation2DModule.hpp"

#include <memory>

#include "2d/navigation/NavMesh2DBinding.hpp"
#include "2d/navigation/Navigation2DBinding.hpp"
#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/modules/AssetsModule.hpp"

namespace haylen::lua::modules {

void Navigation2DModule::install(haylen::core::Engine& engine, lua_State* L) {
    lua::navigation2d::Navigation2DBinding::install(L);

    // The plugin follows a mesh of the cache from the moment it loads, so pushing it only hands it to Lua.
    // clang-format off
    AssetsModule& assets = engine.getService<ScriptPlugin>().getModule<AssetsModule>();
    assets.addPusher<std::shared_ptr<haylen::navigation2d::NavMesh2D>>("navMesh2d", [](lua_State* state, const std::shared_ptr<haylen::navigation2d::NavMesh2D>& asset) {
        lua::Userdata::emplace<haylen::navigation2d::NavMesh2D>(state, asset);
    });
    // clang-format on
}

} // namespace haylen::lua::modules
