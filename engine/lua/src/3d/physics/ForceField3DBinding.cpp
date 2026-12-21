#include "3d/physics/ForceField3DBinding.hpp"

#include <cstddef>
#include <memory>
#include <stdexcept>
#include <vector>

#include "3d/physics/BodyBinding.hpp"
#include "3d/physics/Physics3DBinding.hpp"
#include "3d/physics/WorldBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "math/GerstnerWaves3DBinding.hpp"

namespace haylen::lua::physics3d {

using haylen::physics3d::ForceField3D;

ForceField3D& ForceField3DBinding::check(lua_State* L) {
    ScriptedField& scripted = lua::Userdata::check<ScriptedField>(L, 1);
    if (scripted.world->isDestroyed()) {
        luaL_error(L, "The 3D physics world of the force field was destroyed.");
    }

    return scripted.helper;
}

// Makes a field with `world:addForceField({kind, position, rotation, radius, size, strength, direction, falloff, minDistance, acceleration, replaceGravity, linearDrag, angularDrag, airDrag, density, flow, waves, flowMap, flowMapColumns, exclusions, mask, enabled})`. Its user value is the world object.
int ForceField3DBinding::addForceField(lua_State* L) {
    const std::shared_ptr<haylen::physics3d::World>& world = lua::Userdata::checkShared<haylen::physics3d::World>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    lua::Table::checkFields(L, 2, {kFieldFields});
    Options options;
    lua::Table::readField(L, 2, "kind", options.kind);
    lua::Table::readField(L, 2, "position", options.position);
    lua::Table::readField(L, 2, "rotation", options.rotation);
    lua::Table::readField(L, 2, "radius", options.radius);
    lua::Table::readField(L, 2, "size", options.size);
    lua::Table::readField(L, 2, "strength", options.strength);
    lua::Table::readField(L, 2, "direction", options.direction);
    lua::Table::readField(L, 2, "falloff", options.falloff);
    lua::Table::readField(L, 2, "minDistance", options.minDistance);
    lua::Table::readField(L, 2, "acceleration", options.acceleration);
    lua::Table::readField(L, 2, "replaceGravity", options.replaceGravity);
    lua::Table::readField(L, 2, "linearDrag", options.linearDrag);
    lua::Table::readField(L, 2, "angularDrag", options.angularDrag);
    lua::Table::readField(L, 2, "airDrag", options.airDrag);
    lua::Table::readField(L, 2, "density", options.density);
    lua::Table::readField(L, 2, "flow", options.flow);
    lua::Table::readField(L, 2, "enabled", options.enabled);
    if (lua_getfield(L, 2, "mask") != LUA_TNIL) {
        options.mask = BodyBinding::readCategories(L, -1, "a 3D force field", "mask");
    }

    lua_pop(L, 1);
    readWater(L, 2, options);
    lua::Userdata::emplace<ScriptedField>(L, world, options);
    lua_pushvalue(L, 1);
    lua_setiuservalue(L, -2, 1);
    WorldBinding::keepHelper(L, 1, -1);
    return 1;
}

// The flow map is a list or a float buffer of two numbers for each place, the velocity along `x` and `z` of the box, and an exclusion moves with its `body` when it has one.
void ForceField3DBinding::readWater(lua_State* L, int index, Options& options) {
    if (lua_getfield(L, index, "waves") != LUA_TNIL) {
        options.waves = lua::math::GerstnerWaves3DBinding::read(L, -1);
    }

    lua_pop(L, 1);
    if (lua_getfield(L, index, "flowMap") != LUA_TNIL) {
        std::vector<float> numbers;
        lua::core::FloatBufferBinding::readNumbers(L, lua_gettop(L), "flow map", numbers);
        if (numbers.size() % 2 != 0) {
            throw std::invalid_argument("The flow map of a 3D force field takes two numbers for each place, the velocity along \"x\" and \"z\".");
        }

        for (std::size_t base = 0; base < numbers.size(); base += 2) {
            options.flowMap.push_back({numbers[base], numbers[base + 1]});
        }
    }

    lua_pop(L, 1);
    lua::Table::readField(L, index, "flowMapColumns", options.flowMapColumns);
    if (lua_getfield(L, index, "exclusions") != LUA_TNIL) {
        const int list = lua_gettop(L);
        luaL_checktype(L, list, LUA_TTABLE);
        const auto count = static_cast<lua_Integer>(lua_rawlen(L, list));
        for (lua_Integer item = 1; item <= count; ++item) {
            lua_rawgeti(L, list, item);
            lua::Table::requireItemType(L, "exclusions", item, LUA_TTABLE);
            const int entry = lua_gettop(L);
            lua::Table::checkFields(L, entry, {kExclusionFields});
            ForceField3D::Exclusion exclusion;
            if (lua_getfield(L, entry, "body") != LUA_TNIL) {
                exclusion.body = BodyBinding::check(L, -1);
            }

            lua_pop(L, 1);
            lua::Table::readField(L, entry, "position", exclusion.position);
            lua::Table::readField(L, entry, "rotation", exclusion.rotation);
            lua::Table::readField(L, entry, "size", exclusion.size);
            options.exclusions.push_back(exclusion);
            lua_pop(L, 1);
        }
    }

    lua_pop(L, 1);
}

int ForceField3DBinding::getWaves(lua_State* L) {
    lua::Userdata::emplace<haylen::math::GerstnerWaves3D>(L, check(L).getOptions().waves);
    return 1;
}

int ForceField3DBinding::setWaves(lua_State* L) {
    ForceField3D& field = check(L);
    Options options = field.getOptions();
    options.waves = lua::math::GerstnerWaves3DBinding::read(L, 3);
    field.setOptions(options);
    return 0;
}

int ForceField3DBinding::getTime(lua_State* L) {
    lua::Stack::push(L, check(L).getTime());
    return 1;
}

int ForceField3DBinding::setTime(lua_State* L) {
    check(L).setTime(lua::Stack::read<float>(L, 3));
    return 0;
}

// Returns the point of the surface above or below a point, the normal of the surface and the velocity of the water there with `field:surface(point)`.
int ForceField3DBinding::getSurface(lua_State* L) {
    const ForceField3D::Surface surface = check(L).getSurface(lua::Stack::read<haylen::math::Vec3>(L, 2));
    lua::Stack::push(L, surface.point);
    lua::Stack::push(L, surface.normal);
    lua::Stack::push(L, surface.velocity);
    return 3;
}

// Tells whether a point lies in the area of the field with `field:contains(point)`, which for water is under its surface.
int ForceField3DBinding::contains(lua_State* L) {
    lua::Stack::push(L, check(L).contains(lua::Stack::read<haylen::math::Vec3>(L, 2)));
    return 1;
}

// Returns the box of each exclusion where it lies now as a list of `Obb3D` with `field:exclusionBoxes()`.
int ForceField3DBinding::getExclusionBoxes(lua_State* L) {
    std::vector<haylen::math::Obb3D> boxes;
    check(L).readExclusionBoxes(boxes);
    lua_createtable(L, static_cast<int>(boxes.size()), 0);
    for (std::size_t index = 0; index < boxes.size(); ++index) {
        lua::Userdata::emplace<haylen::math::Obb3D>(L, boxes[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Pushes the bodies around a point away from it with `world:explode({center, radius, impulse, falloff, occlusion, mask})` and returns a list of `{body, point, impulse}`.
int ForceField3DBinding::explode(lua_State* L) {
    haylen::physics3d::World& world = lua::Userdata::check<haylen::physics3d::World>(L, 1);
    if (world.isDestroyed()) {
        return luaL_error(L, "The 3D physics world was destroyed.");
    }

    luaL_checktype(L, 2, LUA_TTABLE);
    lua::Table::checkFields(L, 2, {kExplosionFields});
    haylen::physics3d::Explosion3D::Options options;
    lua::Table::readField(L, 2, "center", options.center);
    lua::Table::readField(L, 2, "radius", options.radius);
    lua::Table::readField(L, 2, "impulse", options.impulse);
    lua::Table::readField(L, 2, "falloff", options.falloff);
    lua::Table::readField(L, 2, "occlusion", options.occlusion);
    if (lua_getfield(L, 2, "mask") != LUA_TNIL) {
        options.mask = BodyBinding::readCategories(L, -1, "an explosion", "mask");
    }

    lua_pop(L, 1);
    const std::vector<haylen::physics3d::Explosion3D::Hit> hits = haylen::physics3d::Explosion3D::explode(world, options);
    lua_createtable(L, static_cast<int>(hits.size()), 0);
    for (std::size_t index = 0; index < hits.size(); ++index) {
        lua_createtable(L, 0, 3);
        Physics3DBinding::pushBody(L, 1, hits[index].body);
        lua_setfield(L, -2, "body");
        lua::Stack::push(L, hits[index].point);
        lua_setfield(L, -2, "point");
        lua::Stack::push(L, hits[index].impulse);
        lua_setfield(L, -2, "impulse");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

template <auto Field> int ForceField3DBinding::getOption(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().*Field);
    return 1;
}

template <auto Field, typename Value> int ForceField3DBinding::setOption(lua_State* L) {
    ForceField3D& field = check(L);
    Options options = field.getOptions();
    options.*Field = lua::Stack::read<Value>(L, 3);
    field.setOptions(options);
    return 0;
}

int ForceField3DBinding::getMask(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(check(L).getOptions().mask));
    return 1;
}

int ForceField3DBinding::setMask(lua_State* L) {
    ForceField3D& field = check(L);
    Options options = field.getOptions();
    options.mask = BodyBinding::readCategories(L, 3, "a 3D force field", "mask");
    field.setOptions(options);
    return 0;
}

int ForceField3DBinding::getBounds(lua_State* L) {
    lua::Stack::push(L, check(L).getBounds());
    return 1;
}

int ForceField3DBinding::getBodyCount(lua_State* L) {
    lua::Stack::push(L, check(L).getBodyCount());
    return 1;
}

int ForceField3DBinding::isValid(lua_State* L) {
    const ScriptedField& scripted = lua::Userdata::check<ScriptedField>(L, 1);
    lua::Stack::push(L, !scripted.world->isDestroyed() && scripted.helper.isValid());
    return 1;
}

int ForceField3DBinding::destroy(lua_State* L) {
    lua::Userdata::check<ScriptedField>(L, 1).helper.destroy();
    lua_getiuservalue(L, 1, 1);
    WorldBinding::releaseHelper(L, -1, 1);
    return 0;
}

void ForceField3DBinding::install(lua_State* L) {
    using haylen::math::Quat;
    using haylen::math::Vec3;
    lua::ClassBuilder<ScriptedField>(L).property("kind", &lua::Binding::native<&getOption<&Options::kind>>, &lua::Binding::native<&setOption<&Options::kind, ForceField3D::Kind>>).property("position", &lua::Binding::native<&getOption<&Options::position>>, &lua::Binding::native<&setOption<&Options::position, Vec3>>).property("rotation", &lua::Binding::native<&getOption<&Options::rotation>>, &lua::Binding::native<&setOption<&Options::rotation, Quat>>).property("radius", &lua::Binding::native<&getOption<&Options::radius>>, &lua::Binding::native<&setOption<&Options::radius, float>>).property("size", &lua::Binding::native<&getOption<&Options::size>>, &lua::Binding::native<&setOption<&Options::size, Vec3>>).property("strength", &lua::Binding::native<&getOption<&Options::strength>>, &lua::Binding::native<&setOption<&Options::strength, float>>).property("direction", &lua::Binding::native<&getOption<&Options::direction>>, &lua::Binding::native<&setOption<&Options::direction, Vec3>>).property("falloff", &lua::Binding::native<&getOption<&Options::falloff>>, &lua::Binding::native<&setOption<&Options::falloff, ForceField3D::Falloff>>).property("minDistance", &lua::Binding::native<&getOption<&Options::minDistance>>, &lua::Binding::native<&setOption<&Options::minDistance, float>>).property("acceleration", &lua::Binding::native<&getOption<&Options::acceleration>>, &lua::Binding::native<&setOption<&Options::acceleration, bool>>).property("replaceGravity", &lua::Binding::native<&getOption<&Options::replaceGravity>>, &lua::Binding::native<&setOption<&Options::replaceGravity, bool>>).property("linearDrag", &lua::Binding::native<&getOption<&Options::linearDrag>>, &lua::Binding::native<&setOption<&Options::linearDrag, float>>).property("angularDrag", &lua::Binding::native<&getOption<&Options::angularDrag>>, &lua::Binding::native<&setOption<&Options::angularDrag, float>>).property("airDrag", &lua::Binding::native<&getOption<&Options::airDrag>>, &lua::Binding::native<&setOption<&Options::airDrag, float>>).property("density", &lua::Binding::native<&getOption<&Options::density>>, &lua::Binding::native<&setOption<&Options::density, float>>).property("flow", &lua::Binding::native<&getOption<&Options::flow>>, &lua::Binding::native<&setOption<&Options::flow, Vec3>>).property("enabled", &lua::Binding::native<&getOption<&Options::enabled>>, &lua::Binding::native<&setOption<&Options::enabled, bool>>).property("waves", &lua::Binding::native<&getWaves>, &lua::Binding::native<&setWaves>).property("time", &lua::Binding::native<&getTime>, &lua::Binding::native<&setTime>).function("surface", &lua::Binding::native<&getSurface>).function("contains", &lua::Binding::native<&contains>).function("exclusionBoxes", &lua::Binding::native<&getExclusionBoxes>).property("mask", &lua::Binding::native<&getMask>, &lua::Binding::native<&setMask>).property("bounds", &lua::Binding::native<&getBounds>).property("bodyCount", &lua::Binding::native<&getBodyCount>).property("valid", &isValid).function("destroy", &lua::Binding::native<&destroy>).install();
}

} // namespace haylen::lua::physics3d
