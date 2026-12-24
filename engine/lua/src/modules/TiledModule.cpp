#include "modules/TiledModule.hpp"

#include <memory>

#include "2d/tiled/Tiled2DBinding.hpp"
#include "haylen/2d/tiled/AutoMapper2D.hpp"
#include "haylen/2d/tiled/Map2D.hpp"
#include "haylen/2d/tiled/TiledWorld2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/modules/AssetsModule.hpp"

namespace haylen::lua::modules {

void TiledModule::install(haylen::core::Engine& engine, lua_State* L) {
    lua::tiled::Tiled2DBinding::install(L);

    // clang-format off
    AssetsModule& assets = engine.getService<ScriptPlugin>().getModule<AssetsModule>();
    assets.addPusher<std::shared_ptr<haylen::tiled::Map2D>>("tiled", [](lua_State* state, const std::shared_ptr<haylen::tiled::Map2D>& asset) {
        lua::tiled::Tiled2DBinding::pushMap(state, asset);
    });
    assets.addPusher<std::shared_ptr<haylen::tiled::AutoMapper2D>>("tiledRules", [](lua_State* state, const std::shared_ptr<haylen::tiled::AutoMapper2D>& asset) {
        lua::tiled::Tiled2DBinding::pushAutoMapper(state, asset);
    });
    assets.addPusher<std::shared_ptr<haylen::tiled::TiledWorld2D>>("tiledWorld", [](lua_State* state, const std::shared_ptr<haylen::tiled::TiledWorld2D>& asset) {
        lua::tiled::Tiled2DBinding::pushWorld(state, *asset);
    });
    // clang-format on
}

} // namespace haylen::lua::modules
