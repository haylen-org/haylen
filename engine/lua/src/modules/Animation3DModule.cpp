#include "haylen/lua/modules/Animation3DModule.hpp"

#include <memory>

#include "3d/animation/Animation3DBinding.hpp"
#include "3d/animation/Timeline3DBinding.hpp"
#include "haylen/3d/animation/Timeline3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/modules/AssetsModule.hpp"

namespace haylen::lua::modules {

void Animation3DModule::install(haylen::core::Engine& engine, lua_State* L) {
    lua::animation3d::Animation3DBinding::install(L);
    AssetsModule& assets = engine.getService<ScriptPlugin>().getModule<AssetsModule>();
    assets.addPusher<std::shared_ptr<haylen::animation3d::Timeline3D>>("timeline3d", &lua::animation3d::Timeline3DBinding::push);
}

} // namespace haylen::lua::modules
