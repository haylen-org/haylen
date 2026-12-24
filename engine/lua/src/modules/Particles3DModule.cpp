#include "haylen/lua/modules/Particles3DModule.hpp"

#include <memory>

#include "3d/particles/Particles3DBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/modules/AssetsModule.hpp"

namespace haylen::lua::modules {

void Particles3DModule::install(haylen::core::Engine& engine, lua_State* L) {
    lua::particles3d::Particles3DBinding::install(L);

    // clang-format off
    AssetsModule& assets = engine.getService<ScriptPlugin>().getModule<AssetsModule>();
    assets.addPusher<std::shared_ptr<haylen::particles3d::ParticleEffect3D>>("particles3d", [](lua_State* state, const std::shared_ptr<haylen::particles3d::ParticleEffect3D>& asset) {
        lua::particles3d::Particles3DBinding::pushEffect(state, asset);
    });
    // clang-format on
}

} // namespace haylen::lua::modules
