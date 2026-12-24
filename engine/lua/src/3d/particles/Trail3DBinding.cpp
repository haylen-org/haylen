#include "3d/particles/Trail3DBinding.hpp"

#include <cstddef>

#include "3d/particles/ParticleMethods3D.hpp"
#include "3d/particles/ParticleOptions3D.hpp"
#include "haylen/lua/3d/RenderParts3D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::particles3d {

using haylen::particles3d::Trail3D;

int Trail3DBinding::configure(lua_State* L) {
    Trail3D& trail = lua::Userdata::check<Trail3D>(L, 1);
    trail.setOptions(ParticleOptions3D::readTrail(L, 2, trail.getOptions()));
    return 0;
}

int Trail3DBinding::getConfig(lua_State* L) {
    ParticleOptions3D::pushTrail(L, lua::Userdata::check<Trail3D>(L, 1).getOptions());
    return 1;
}

int Trail3DBinding::point(lua_State* L) {
    const Trail3D& trail = lua::Userdata::check<Trail3D>(L, 1);
    const lua_Integer index = luaL_checkinteger(L, 2);
    luaL_argcheck(L, index >= 1 && static_cast<std::size_t>(index) <= trail.getCount(), 2, "the trail has no point at this index");
    lua::Stack::push(L, trail.getPoint(static_cast<std::size_t>(index - 1)));
    return 1;
}

void Trail3DBinding::install(lua_State* L) {
    lua::ClassBuilder<Trail3D> builder(L);
    ParticleMethods3D<Trail3D>::addPlace(builder);
    // clang-format off
    builder.method<&Trail3D::update>("update")
        .function("configure", &lua::Binding::native<&configure>)
        .function("point", &lua::Binding::native<&point>)
        .method<&Trail3D::teleport>("teleport")
        .accessor<&Trail3D::isEmitting, &Trail3D::setEmitting>("emitting")
        .property("config", &lua::Binding::native<&getConfig>)
        .meta("__eq", &lua::Binding::native<&lua::Userdata::equal<Trail3D>>)
        .install();
    // clang-format on
    lua::RenderParts3D::add<Trail3D>(L);
}

} // namespace haylen::lua::particles3d
