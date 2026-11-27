#include "3d/physics/Character3DBinding.hpp"

#include <memory>

#include "3d/physics/BodyBinding.hpp"
#include "3d/physics/CollisionShape3DBinding.hpp"
#include "3d/physics/Physics3DBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::physics3d {

using haylen::physics3d::Character3D;

Character3D& Character3DBinding::check(lua_State* L) {
    ScriptedCharacter& scripted = lua::Userdata::check<ScriptedCharacter>(L, 1);
    if (scripted.world->isDestroyed()) {
        luaL_error(L, "The 3D physics world of the character was destroyed.");
    }

    if (!scripted.helper.isValid()) {
        luaL_error(L, "The 3D character was destroyed.");
    }

    return scripted.helper;
}

// Reads the option `innerShape`: a shape for the body of the character, or `false` for a character without one.
void Character3DBinding::readInnerShape(lua_State* L, Options& options) {
    const int type = lua_getfield(L, 2, "innerShape");
    if (type == LUA_TBOOLEAN) {
        if (lua_toboolean(L, -1)) {
            luaL_error(L, "The option \"innerShape\" of a 3D character takes a shape, or false for a character without a body.");
        }

        options.innerBody = false;
    } else if (type != LUA_TNIL) {
        options.innerShape = CollisionShape3DBinding::check(L, -1);
    }

    lua_pop(L, 1);
}

// Makes a character with `world:addCharacter({shape, position, rotation, up, maxSlopeAngle, stepHeight, floorDistance, mass, strength, padding, recoverySpeed, predictiveDistance, gravity, category, mask, innerShape, enabled})`. Its user value is the world object.
int Character3DBinding::addCharacter(lua_State* L) {
    const std::shared_ptr<haylen::physics3d::World>& world = lua::Userdata::checkShared<haylen::physics3d::World>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    lua::Table::checkFields(L, 2, {kCharacterFields});
    Options options;
    if (lua_getfield(L, 2, "shape") == LUA_TNIL) {
        luaL_error(L, "A 3D character needs the option \"shape\", such as \"physics3d.newCapsule(1.8, 0.3)\".");
    }

    options.shape = CollisionShape3DBinding::check(L, -1);
    lua_pop(L, 1);
    lua::Table::readField(L, 2, "position", options.position);
    lua::Table::readField(L, 2, "rotation", options.rotation);
    lua::Table::readField(L, 2, "up", options.up);
    lua::Table::readField(L, 2, "maxSlopeAngle", options.maxSlopeAngle);
    lua::Table::readField(L, 2, "stepHeight", options.stepHeight);
    lua::Table::readField(L, 2, "floorDistance", options.floorDistance);
    lua::Table::readField(L, 2, "mass", options.mass);
    lua::Table::readField(L, 2, "strength", options.strength);
    lua::Table::readField(L, 2, "padding", options.padding);
    lua::Table::readField(L, 2, "recoverySpeed", options.recoverySpeed);
    lua::Table::readField(L, 2, "predictiveDistance", options.predictiveDistance);
    lua::Table::readField(L, 2, "gravity", options.gravity);
    lua::Table::readField(L, 2, "enabled", options.enabled);
    if (lua_getfield(L, 2, "mask") != LUA_TNIL) {
        options.mask = BodyBinding::readCategories(L, -1, "a 3D character", "mask");
    }

    lua_pop(L, 1);
    if (lua_getfield(L, 2, "category") != LUA_TNIL) {
        options.category = BodyBinding::readCategories(L, -1, "a 3D character", "category");
    }

    lua_pop(L, 1);
    readInnerShape(L, options);
    lua::Userdata::emplace<ScriptedCharacter>(L, world, std::move(options));
    lua_pushvalue(L, 1);
    lua_setiuservalue(L, -2, 1);
    return 1;
}

// Switches to another shape with `setShape(shape)` and returns whether it fit where the character stands.
int Character3DBinding::setShape(lua_State* L) {
    lua::Stack::push(L, check(L).setShape(CollisionShape3DBinding::check(L, 2)));
    return 1;
}

int Character3DBinding::update(lua_State* L) {
    check(L).update(lua::Stack::read<float>(L, 2));
    return 0;
}

int Character3DBinding::destroy(lua_State* L) {
    lua::Userdata::check<ScriptedCharacter>(L, 1).helper.destroy();
    return 0;
}

int Character3DBinding::isValid(lua_State* L) {
    const ScriptedCharacter& scripted = lua::Userdata::check<ScriptedCharacter>(L, 1);
    lua::Stack::push(L, !scripted.world->isDestroyed() && scripted.helper.isValid());
    return 1;
}

int Character3DBinding::getVelocity(lua_State* L) {
    lua::Stack::push(L, check(L).getVelocity());
    return 1;
}

int Character3DBinding::setVelocity(lua_State* L) {
    check(L).setVelocity(lua::Stack::read<haylen::math::Vec3>(L, 3));
    return 0;
}

int Character3DBinding::getPosition(lua_State* L) {
    lua::Stack::push(L, check(L).getTransform().position);
    return 1;
}

int Character3DBinding::setPosition(lua_State* L) {
    Character3D& character = check(L);
    character.setTransform({.position = lua::Stack::read<haylen::math::Vec3>(L, 3), .rotation = character.getTransform().rotation});
    return 0;
}

int Character3DBinding::getRotation(lua_State* L) {
    lua::Stack::push(L, check(L).getTransform().rotation);
    return 1;
}

int Character3DBinding::setRotation(lua_State* L) {
    Character3D& character = check(L);
    character.setTransform({.position = character.getTransform().position, .rotation = lua::Stack::read<haylen::math::Quat>(L, 3)});
    return 0;
}

int Character3DBinding::isOnGround(lua_State* L) {
    lua::Stack::push(L, check(L).isOnGround());
    return 1;
}

// Returns `{state, position, normal, velocity, body}`, where `body` is `nil` without a body under the character.
int Character3DBinding::ground(lua_State* L) {
    const Character3D::Ground standing = check(L).getGround();
    lua_createtable(L, 0, 5);
    lua::Stack::push(L, standing.state);
    lua_setfield(L, -2, "state");
    lua::Stack::push(L, standing.position);
    lua_setfield(L, -2, "position");
    lua::Stack::push(L, standing.normal);
    lua_setfield(L, -2, "normal");
    lua::Stack::push(L, standing.velocity);
    lua_setfield(L, -2, "velocity");
    if (standing.body) {
        lua_getiuservalue(L, 1, 1);
        Physics3DBinding::pushBody(L, -1, *standing.body);
        lua_remove(L, -2);
        lua_setfield(L, -2, "body");
    }

    return 1;
}

int Character3DBinding::getShape(lua_State* L) {
    CollisionShape3DBinding::push(L, check(L).getOptions().shape);
    return 1;
}

// Returns the body that moves with the character, or `nil` for a character without one.
int Character3DBinding::getBody(lua_State* L) {
    const std::optional<haylen::physics3d::Body> body = check(L).getBody();
    if (!body) {
        lua_pushnil(L);
        return 1;
    }

    lua_getiuservalue(L, 1, 1);
    Physics3DBinding::pushBody(L, -1, *body);
    lua_remove(L, -2);
    return 1;
}

template <auto Field> int Character3DBinding::getOption(lua_State* L) {
    lua::Stack::push(L, check(L).getOptions().*Field);
    return 1;
}

template <auto Field, typename Value> int Character3DBinding::setOption(lua_State* L) {
    Character3D& character = check(L);
    Options options = character.getOptions();
    options.*Field = lua::Stack::read<Value>(L, 3);
    character.setOptions(options);
    return 0;
}

int Character3DBinding::getMask(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(check(L).getOptions().mask));
    return 1;
}

int Character3DBinding::setMask(lua_State* L) {
    Character3D& character = check(L);
    Options options = character.getOptions();
    options.mask = BodyBinding::readCategories(L, 3, "a 3D character", "mask");
    character.setOptions(options);
    return 0;
}

void Character3DBinding::install(lua_State* L) {
    using haylen::math::Vec3;
    lua::ClassBuilder<ScriptedCharacter>(L).function("setShape", &lua::Binding::native<&setShape>).function("update", &lua::Binding::native<&update>).function("ground", &lua::Binding::native<&ground>).function("destroy", &lua::Binding::native<&destroy>).property("valid", &isValid).property("velocity", &lua::Binding::native<&getVelocity>, &lua::Binding::native<&setVelocity>).property("position", &lua::Binding::native<&getPosition>, &lua::Binding::native<&setPosition>).property("rotation", &lua::Binding::native<&getRotation>, &lua::Binding::native<&setRotation>).property("onGround", &lua::Binding::native<&isOnGround>).property("shape", &lua::Binding::native<&getShape>).property("body", &lua::Binding::native<&getBody>).property("up", &lua::Binding::native<&getOption<&Options::up>>, &lua::Binding::native<&setOption<&Options::up, Vec3>>).property("maxSlopeAngle", &lua::Binding::native<&getOption<&Options::maxSlopeAngle>>, &lua::Binding::native<&setOption<&Options::maxSlopeAngle, float>>).property("stepHeight", &lua::Binding::native<&getOption<&Options::stepHeight>>, &lua::Binding::native<&setOption<&Options::stepHeight, float>>).property("floorDistance", &lua::Binding::native<&getOption<&Options::floorDistance>>, &lua::Binding::native<&setOption<&Options::floorDistance, float>>).property("mass", &lua::Binding::native<&getOption<&Options::mass>>, &lua::Binding::native<&setOption<&Options::mass, float>>).property("strength", &lua::Binding::native<&getOption<&Options::strength>>, &lua::Binding::native<&setOption<&Options::strength, float>>).property("recoverySpeed", &lua::Binding::native<&getOption<&Options::recoverySpeed>>, &lua::Binding::native<&setOption<&Options::recoverySpeed, float>>).property("padding", &lua::Binding::native<&getOption<&Options::padding>>).property("predictiveDistance", &lua::Binding::native<&getOption<&Options::predictiveDistance>>).property("gravity", &lua::Binding::native<&getOption<&Options::gravity>>, &lua::Binding::native<&setOption<&Options::gravity, bool>>).property("enabled", &lua::Binding::native<&getOption<&Options::enabled>>, &lua::Binding::native<&setOption<&Options::enabled, bool>>).property("mask", &lua::Binding::native<&getMask>, &lua::Binding::native<&setMask>).install();
}

} // namespace haylen::lua::physics3d
