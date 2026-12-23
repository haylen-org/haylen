#include "modules/Lighting3DModule.hpp"

#include "3d/lighting/Environment3DBinding.hpp"
#include "3d/lighting/Fog3DBinding.hpp"
#include "3d/lighting/LightHarmonics3DBinding.hpp"
#include "3d/lighting/LightProbes3DBinding.hpp"
#include "3d/lighting/LightProfile3DBinding.hpp"
#include "3d/lighting/TimeOfDay3DBinding.hpp"
#include "haylen/3d/lighting/LightProfile3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/modules/AssetsModule.hpp"

namespace haylen::lua::modules {

void Lighting3DModule::install(haylen::core::Engine& engine, lua_State* L) {
    lua::lighting3d::Environment3DBinding::install(L);
    lua::lighting3d::Fog3DBinding::install(L);
    lua::lighting3d::LightHarmonics3DBinding::install(L);
    lua::lighting3d::LightProbes3DBinding::install(L);
    lua::lighting3d::LightProfile3DBinding::install(L);
    lua::lighting3d::TimeOfDay3DBinding::install(L);
    engine.getService<ScriptPlugin>().getModule<AssetsModule>().addPusher<haylen::lighting3d::LightProfile3D>("lightProfile3d", &lua::lighting3d::LightProfile3DBinding::push);
}

} // namespace haylen::lua::modules
