#include "3d/particles/Cloth3DBinding.hpp"

#include <optional>
#include <vector>

#include "3d/graphics/Mesh3DBinding.hpp"
#include "3d/graphics/MeshData3DBinding.hpp"
#include "3d/particles/ParticleMethods3D.hpp"
#include "haylen/3d/particles/Particles3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/gpu/Device.hpp"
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

using haylen::particles3d::Cloth3D;

// Makes a cloth with `newCloth(data[, {pinned, pinnedBox, position, rotation, simulation, substeps, iterations, stiffness, foldStiffness, selfCollision, damping, drag, gravity, wind, gusts, gustLength, thickness, friction, box, motion}])`, which counts the pinned vertices from 1.
int Cloth3DBinding::newCloth(lua_State* L) {
    const haylen::graphics3d::MeshData3D& data = lua::Userdata::check<haylen::graphics3d::MeshData3D>(L, 1);
    Cloth3D::Options options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kFields})) {
        if (fields->push("pinned")) {
            options.pinned = lua::graphics3d::Mesh3DBinding::readIndices(L, lua_gettop(L), haylen::gpu::Device::IndexType::Uint32);
            lua_pop(L, 1);
        }

        fields->read("pinnedBox", options.pinnedBox);
        fields->read("position", options.position);
        fields->read("rotation", options.rotation);
        fields->read("simulation", options.simulation);
        fields->read("substeps", options.substeps);
        fields->read("iterations", options.iterations);
        fields->read("stiffness", options.stiffness);
        fields->read("foldStiffness", options.foldStiffness);
        fields->read("selfCollision", options.selfCollision);
        fields->read("damping", options.damping);
        fields->read("drag", options.drag);
        fields->read("gravity", options.gravity);
        fields->read("wind", options.wind);
        fields->read("gusts", options.gusts);
        fields->read("gustLength", options.gustLength);
        fields->read("thickness", options.thickness);
        fields->read("friction", options.friction);
        fields->read("box", options.box);
        fields->read("motion", options.motion);
    }

    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::particles3d::Particles3DPlugin>().makeCloth(data, options));
    return 1;
}

// Moves the pinned vertices with `setPose(position[, rotation])`, which keeps the rotation without one.
int Cloth3DBinding::setPose(lua_State* L) {
    Cloth3D& cloth = lua::Userdata::check<Cloth3D>(L, 1);
    const haylen::math::Quat rotation = lua_isnoneornil(L, 3) ? cloth.getRotation() : lua::Stack::read<haylen::math::Quat>(L, 3);
    cloth.setPose(lua::Stack::read<haylen::math::Vec3>(L, 2), rotation);
    return 0;
}

// Places the balls and the capsules that the cloth lies on with `setObstacles({{position, tip, radius, velocity}, ...})`.
int Cloth3DBinding::setObstacles(lua_State* L) {
    Cloth3D& cloth = lua::Userdata::check<Cloth3D>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    std::vector<Cloth3D::Obstacle> obstacles;
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, 2));
    for (lua_Integer place = 1; place <= count; ++place) {
        lua_rawgeti(L, 2, place);
        lua::Table::requireItemType(L, "obstacles", place, LUA_TTABLE);
        const lua::Options fields(L, -1, {kObstacleFields});
        Cloth3D::Obstacle& obstacle = obstacles.emplace_back();
        fields.read("position", obstacle.position);
        fields.read("tip", obstacle.tip);
        fields.read("radius", obstacle.radius);
        fields.read("velocity", obstacle.velocity);
        lua_pop(L, 1);
    }

    cloth.setObstacles(obstacles);
    return 0;
}

int Cloth3DBinding::getMesh(lua_State* L) {
    lua::Userdata::emplace<haylen::graphics3d::Mesh3D>(L, lua::Userdata::check<Cloth3D>(L, 1).getMesh());
    return 1;
}

void Cloth3DBinding::install(lua_State* L) {
    lua::ClassBuilder<Cloth3D> builder(L);
    ParticleMethods3D<Cloth3D>::addCollisionField(builder);
    ParticleMethods3D<Cloth3D>::addPositions(builder);
    // clang-format off
    builder.method<&Cloth3D::update>("update")
        .method<&Cloth3D::release>("release")
        .method<&Cloth3D::restart>("restart")
        .function("setPose", &lua::Binding::native<&setPose>)
        .function("setObstacles", &lua::Binding::native<&setObstacles>)
        .accessor<&Cloth3D::getGravity, &Cloth3D::setGravity>("gravity")
        .accessor<&Cloth3D::getWind, &Cloth3D::setWind>("wind")
        .accessor<&Cloth3D::getGusts, &Cloth3D::setGusts>("gusts")
        .property("position", &lua::Binding::method<&Cloth3D::getPosition>)
        .property("rotation", &lua::Binding::method<&Cloth3D::getRotation>)
        .property("mesh", &lua::Binding::native<&getMesh>)
        .property("pointCount", &lua::Binding::method<&Cloth3D::getPointCount>)
        .property("held", &lua::Binding::method<&Cloth3D::isHeld>)
        .property("simulation", &lua::Binding::method<&Cloth3D::getSimulation>)
        .meta("__eq", &lua::Binding::native<&lua::Userdata::equal<Cloth3D>>)
        .install();
    // clang-format on
    lua::RegisteredObjects::add<Cloth3D>(L);
}

} // namespace haylen::lua::particles3d
