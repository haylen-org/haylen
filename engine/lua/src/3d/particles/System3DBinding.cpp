#include "3d/particles/System3DBinding.hpp"

#include <cstddef>
#include <string_view>

#include "3d/particles/Emitter3DBinding.hpp"
#include "3d/particles/ParticleMethods3D.hpp"
#include "haylen/lua/3d/RenderParts3D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::particles3d {

using haylen::particles3d::System3D;

int System3DBinding::emitter(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<System3D>(L, 1).findEmitter(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

int System3DBinding::emitters(lua_State* L) {
    const System3D& system = lua::Userdata::check<System3D>(L, 1);
    lua_createtable(L, static_cast<int>(system.getEmitterCount()), 0);
    for (std::size_t index = 0; index < system.getEmitterCount(); ++index) {
        lua::Stack::push(L, system.getEmitter(index));
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

void System3DBinding::install(lua_State* L) {
    lua::ClassBuilder<System3D> builder(L);
    ParticleMethods3D<System3D>::addPlace(builder);
    ParticleMethods3D<System3D>::addEmission(builder);
    // clang-format off
    builder.function("emitter", &lua::Binding::native<&emitter>)
        .function("emitters", &lua::Binding::native<&emitters>)
        .meta("__eq", &lua::Binding::native<&lua::Userdata::equal<System3D>>)
        .install();
    // clang-format on
    lua::RenderParts3D::add<System3D>(L);
}

} // namespace haylen::lua::particles3d
