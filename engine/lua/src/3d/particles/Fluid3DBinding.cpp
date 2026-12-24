#include "3d/particles/Fluid3DBinding.hpp"

#include <optional>
#include <vector>

#include "3d/graphics/Mesh3DBinding.hpp"
#include "3d/particles/ParticleMethods3D.hpp"
#include "haylen/3d/particles/Particles3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::particles3d {

using haylen::particles3d::Fluid3D;

// Makes a liquid with `newFluid([{box, radius, method, simulation, iterations, viscosity, friction, restitution, gravity, maxSpeed, maxParticles, maxTriangles}])`.
int Fluid3DBinding::newFluid(lua_State* L) {
    Fluid3D::Options options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kFields})) {
        fields->read("box", options.box);
        fields->read("radius", options.radius);
        fields->read("method", options.method);
        fields->read("simulation", options.simulation);
        fields->read("iterations", options.iterations);
        fields->read("viscosity", options.viscosity);
        fields->read("friction", options.friction);
        fields->read("restitution", options.restitution);
        fields->read("gravity", options.gravity);
        fields->read("maxSpeed", options.maxSpeed);
        fields->read("maxParticles", options.maxParticles);
        fields->read("maxTriangles", options.maxTriangles);
    }

    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::particles3d::Particles3DPlugin>().makeFluid(options));
    return 1;
}

// Adds a particle with `spawn(position[, velocity])` and returns whether the fluid had room for it.
int Fluid3DBinding::spawn(lua_State* L) {
    const haylen::math::Vec3 velocity = lua_isnoneornil(L, 3) ? haylen::math::Vec3{} : lua::Stack::read<haylen::math::Vec3>(L, 3);
    lua::Stack::push(L, lua::Userdata::check<Fluid3D>(L, 1).spawn(lua::Stack::read<haylen::math::Vec3>(L, 2), velocity));
    return 1;
}

// Fills a box with `fill(area[, velocity])` and returns how many particles it added.
int Fluid3DBinding::fill(lua_State* L) {
    const haylen::math::Vec3 velocity = lua_isnoneornil(L, 3) ? haylen::math::Vec3{} : lua::Stack::read<haylen::math::Vec3>(L, 3);
    const std::size_t added = lua::Userdata::check<Fluid3D>(L, 1).fill(lua::Stack::read<haylen::math::Box3D>(L, 2), velocity);
    lua_pushinteger(L, static_cast<lua_Integer>(added));
    return 1;
}

// Places the balls that the liquid flows around with `setObstacles({{position, radius, velocity}, ...})`.
int Fluid3DBinding::setObstacles(lua_State* L) {
    Fluid3D& fluid = lua::Userdata::check<Fluid3D>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    std::vector<Fluid3D::Obstacle> obstacles;
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, 2));
    for (lua_Integer place = 1; place <= count; ++place) {
        lua_rawgeti(L, 2, place);
        lua::Table::requireItemType(L, "obstacles", place, LUA_TTABLE);
        const lua::Options fields(L, -1, {kObstacleFields});
        Fluid3D::Obstacle& obstacle = obstacles.emplace_back();
        fields.read("position", obstacle.position);
        fields.read("radius", obstacle.radius);
        fields.read("velocity", obstacle.velocity);
        lua_pop(L, 1);
    }

    fluid.setObstacles(obstacles);
    return 0;
}

int Fluid3DBinding::getMesh(lua_State* L) {
    lua::Userdata::emplace<haylen::graphics3d::Mesh3D>(L, lua::Userdata::check<Fluid3D>(L, 1).getMesh());
    return 1;
}

int Fluid3DBinding::getRadius(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Fluid3D>(L, 1).getOptions().radius);
    return 1;
}

int Fluid3DBinding::getMethod(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Fluid3D>(L, 1).getOptions().method);
    return 1;
}

void Fluid3DBinding::install(lua_State* L) {
    lua::ClassBuilder<Fluid3D> builder(L);
    ParticleMethods3D<Fluid3D>::addCollisionField(builder);
    ParticleMethods3D<Fluid3D>::addPositions(builder);
    // clang-format off
    builder.method<&Fluid3D::update>("update")
        .method<&Fluid3D::clear>("clear")
        .function("spawn", &lua::Binding::native<&spawn>)
        .function("fill", &lua::Binding::native<&fill>)
        .function("setObstacles", &lua::Binding::native<&setObstacles>)
        .accessor<&Fluid3D::getGravity, &Fluid3D::setGravity>("gravity")
        .accessor<&Fluid3D::getViscosity, &Fluid3D::setViscosity>("viscosity")
        .property("mesh", &lua::Binding::native<&getMesh>)
        .property("count", &lua::Binding::method<&Fluid3D::getCount>)
        .property("radius", &lua::Binding::native<&getRadius>)
        .property("method", &lua::Binding::native<&getMethod>)
        .property("simulation", &lua::Binding::method<&Fluid3D::getSimulation>)
        .meta("__eq", &lua::Binding::native<&lua::Userdata::equal<Fluid3D>>)
        .install();
    // clang-format on
    lua::RegisteredObjects::add<Fluid3D>(L);
}

} // namespace haylen::lua::particles3d
