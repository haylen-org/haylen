#include "haylen/lua/modules/Terrain3DModule.hpp"

#include <memory>

#include "3d/terrain/Terrain3DBinding.hpp"
#include "3d/terrain/TileMap3DBinding.hpp"
#include "3d/terrain/Tileset3DBinding.hpp"
#include "haylen/3d/terrain/Terrain3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/modules/AssetsModule.hpp"

namespace haylen::lua::modules {

void Terrain3DModule::install(haylen::core::Engine& engine, lua_State* L) {
    lua::terrain3d::Terrain3DBinding::install(L);

    // clang-format off
    AssetsModule& assets = engine.getService<ScriptPlugin>().getModule<AssetsModule>();
    assets.addPusher<std::shared_ptr<haylen::terrain3d::Terrain3D>>("terrain3d", [](lua_State* state, const std::shared_ptr<haylen::terrain3d::Terrain3D>& asset) {
        lua::Userdata::emplace<haylen::terrain3d::Terrain3D>(state, asset);
    });
    assets.addPusher<std::shared_ptr<haylen::terrain3d::Tileset3D>>("tileset3d", [](lua_State* state, const std::shared_ptr<haylen::terrain3d::Tileset3D>& asset) {
        lua::Userdata::emplace<haylen::terrain3d::Tileset3D>(state, asset);
    });
    assets.addPusher<std::shared_ptr<haylen::terrain3d::TileMap3D>>("tileMap3d", [](lua_State* state, const std::shared_ptr<haylen::terrain3d::TileMap3D>& asset) {
        lua::Userdata::emplace<haylen::terrain3d::TileMap3D>(state, asset);
    });
    // clang-format on
}

} // namespace haylen::lua::modules
