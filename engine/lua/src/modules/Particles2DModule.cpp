#include "haylen/lua/modules/Particles2DModule.hpp"

#include <memory>

#include "2d/particles/Particles2DBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/modules/AssetsModule.hpp"

namespace haylen::lua::modules {

void Particles2DModule::install(haylen::core::Engine& engine, lua_State* L) {
    lua::particles2d::Particles2DBinding::install(L);

    // clang-format off
    AssetsModule& assets = engine.getService<ScriptPlugin>().getModule<AssetsModule>();
    assets.addPusher<std::shared_ptr<haylen::particles2d::ParticleEffect2D>>("particles2d", [](lua_State* state, const std::shared_ptr<haylen::particles2d::ParticleEffect2D>& asset) {
        lua::particles2d::Particles2DBinding::pushEffect(state, asset);
    });
    assets.addPusher<std::shared_ptr<haylen::particles2d::ImageShape2D>>("imageShape2d", [](lua_State* state, const std::shared_ptr<haylen::particles2d::ImageShape2D>& asset) {
        lua::particles2d::Particles2DBinding::pushImageShape(state, asset);
    });
    // clang-format on
}

} // namespace haylen::lua::modules
