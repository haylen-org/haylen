#include "3d/graphics/VoxelGlobalIllumination3DBinding.hpp"

#include <lua.hpp>

#include <memory>

#include "3d/graphics/ViewEffect3DBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::VoxelGlobalIllumination3D;

int VoxelGlobalIllumination3DBinding::create(lua_State* L) {
    VoxelGlobalIllumination3D::Options options;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        const lua::Options fields(L, 1, {kFields});
        fields.read("voxelSize", options.voxelSize);
        fields.read("centerDistance", options.centerDistance);
        fields.read("distance", options.distance);
        fields.read("roughnessFade", options.roughnessFade);
        fields.read("history", options.history);
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    lua::Userdata::emplace<VoxelGlobalIllumination3D>(L, std::make_shared<VoxelGlobalIllumination3D>(engine.getGraphics(), options));
    return 1;
}

void VoxelGlobalIllumination3DBinding::install(lua_State* L) {
    lua::ClassBuilder<VoxelGlobalIllumination3D>(L).property("voxelSize", &lua::Binding::native<&ViewEffect3DBinding::getOption<VoxelGlobalIllumination3D, &VoxelGlobalIllumination3D::Options::voxelSize>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<VoxelGlobalIllumination3D, &VoxelGlobalIllumination3D::Options::voxelSize>>).property("centerDistance", &lua::Binding::native<&ViewEffect3DBinding::getOption<VoxelGlobalIllumination3D, &VoxelGlobalIllumination3D::Options::centerDistance>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<VoxelGlobalIllumination3D, &VoxelGlobalIllumination3D::Options::centerDistance>>).property("distance", &lua::Binding::native<&ViewEffect3DBinding::getOption<VoxelGlobalIllumination3D, &VoxelGlobalIllumination3D::Options::distance>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<VoxelGlobalIllumination3D, &VoxelGlobalIllumination3D::Options::distance>>).property("roughnessFade", &lua::Binding::native<&ViewEffect3DBinding::getOption<VoxelGlobalIllumination3D, &VoxelGlobalIllumination3D::Options::roughnessFade>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<VoxelGlobalIllumination3D, &VoxelGlobalIllumination3D::Options::roughnessFade>>).property("history", &lua::Binding::native<&ViewEffect3DBinding::getOption<VoxelGlobalIllumination3D, &VoxelGlobalIllumination3D::Options::history>>, &lua::Binding::native<&ViewEffect3DBinding::setOption<VoxelGlobalIllumination3D, &VoxelGlobalIllumination3D::Options::history>>).function("support", &lua::Binding::native<&ViewEffect3DBinding::support<VoxelGlobalIllumination3D>>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<VoxelGlobalIllumination3D>>).install();
}

} // namespace haylen::lua::graphics3d
