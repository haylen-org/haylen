#include "modules/TiledModule.hpp"

#include <memory>

#include "2d/tiled/TiledBinding.hpp"
#include "haylen/2d/tiled/AutoMapper.hpp"
#include "haylen/2d/tiled/Map2D.hpp"
#include "haylen/2d/tiled/World.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/modules/AssetsModule.hpp"

namespace haylen::lua::modules {

void TiledModule::install(haylen::core::Engine& engine, lua_State* L) {
    lua::tiled::TiledBinding::install(L);

    // clang-format off
    AssetsModule& assets = engine.getService<ScriptPlugin>().getModule<AssetsModule>();
    assets.addPusher<std::shared_ptr<haylen::tiled::Map2D>>("tiled", [](lua_State* state, const std::shared_ptr<haylen::tiled::Map2D>& asset) {
        lua::tiled::TiledBinding::pushMap(state, asset);
    });
    assets.addPusher<std::shared_ptr<haylen::tiled::AutoMapper>>("tiledRules", [](lua_State* state, const std::shared_ptr<haylen::tiled::AutoMapper>& asset) {
        lua::tiled::TiledBinding::pushAutoMapper(state, asset);
    });
    assets.addPusher<std::shared_ptr<haylen::tiled::World>>("tiledWorld", [](lua_State* state, const std::shared_ptr<haylen::tiled::World>& asset) {
        lua::tiled::TiledBinding::pushWorld(state, *asset);
    });
    // clang-format on
}

} // namespace haylen::lua::modules
