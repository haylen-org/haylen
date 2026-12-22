#include "3d/animation/ScriptedModifierKind3D.hpp"

#include <exception>
#include <format>
#include <stdexcept>
#include <utility>

#include "3d/animation/ModifierPose3DBinding.hpp"
#include "3d/animation/ScriptedModifier3D.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::animation3d {

// The tables of the modifiers live in a table of the kind by their numbers, and one pose that the kind lends its functions serves every modifier, since a function of one modifier never runs inside another.
ScriptedModifierKind3D::ScriptedModifierKind3D(lua_State* L, std::string kindName, std::shared_ptr<lua::Owners::Function> factory) : name(std::move(kindName)), main(lua::Runtime::getMainThread(L)), function(std::move(factory)) {
    lua_newtable(L);
    tables = lua::Reference(L, -1);
    lua_pop(L, 1);

    lent = &lua::Userdata::emplace<ScriptedModifierPose3D>(L);
    poseValue = lua::Reference(L, -1);
    lua_pop(L, 1);
}

std::shared_ptr<haylen::animation3d::SkeletonModifier3D> ScriptedModifierKind3D::make(const haylen::core::JsonReader& description) {
    lua_State* L = main;
    const int top = lua_gettop(L);
    if (!function->push(L)) {
        throw std::invalid_argument(std::format("The kind of skeleton modifier \"{}\" ended with its owner.", name));
    }

    lua::JsonConverter::push(L, description.getValue());
    lua::Runtime::protectedCall(L, 1, 1);
    const int table = lua_gettop(L);
    if (!lua_istable(L, table)) {
        lua_settop(L, top);
        throw std::invalid_argument(std::format("The function of the kind of skeleton modifier \"{}\" returned no modifier. Return a table with the function \"apply\".", name));
    }

    try {
        checkFunction(table, "apply", true);
        checkFunction(table, "reset", false);
        checkFunction(table, "moving", false);
    } catch (const std::exception&) {
        lua_settop(L, top);
        throw;
    }

    ++count;
    tables.push(L);
    lua_pushvalue(L, table);
    lua_rawseti(L, -2, count);
    lua_settop(L, top);
    return std::make_shared<ScriptedModifier3D>(weak_from_this(), count);
}

// The pose leaves the script as the call ends, also when the call fails, whose error leaves the stack as it was, so a pose that the script keeps refuses every use.
void ScriptedModifierKind3D::apply(lua_Integer modifier, const haylen::animation3d::SkeletonModifier3D& owner, haylen::animation3d::ModifierPose3D& pose) {
    lua_State* L = main;
    if (!pushFunction(modifier, "apply")) {
        return;
    }

    poseValue.push(L);
    lent->pose = &pose;
    lent->modifier = &owner;
    try {
        lua::Runtime::protectedCall(L, 1, 0);
    } catch (const std::exception&) {
        *lent = {};
        throw;
    }

    *lent = {};
}

bool ScriptedModifierKind3D::isMoving(lua_Integer modifier) const {
    lua_State* L = main;
    if (!pushFunction(modifier, "moving")) {
        return false;
    }

    lua::Runtime::protectedCall(L, 0, 1);
    const bool moving = lua_toboolean(L, -1) != 0;
    lua_pop(L, 1);
    return moving;
}

void ScriptedModifierKind3D::reset(lua_Integer modifier) {
    if (!pushFunction(modifier, "reset")) {
        return;
    }

    lua::Runtime::protectedCall(main, 0, 0);
}

void ScriptedModifierKind3D::forget(lua_Integer modifier) noexcept {
    lua_State* L = main;
    tables.push(L);
    lua_pushnil(L);
    lua_rawseti(L, -2, modifier);
    lua_pop(L, 1);
}

bool ScriptedModifierKind3D::pushFunction(lua_Integer modifier, const char* field) const {
    lua_State* L = main;
    tables.push(L);
    if (lua_rawgeti(L, -1, modifier) != LUA_TTABLE) {
        lua_pop(L, 2);
        return false;
    }

    lua_getfield(L, -1, field);
    if (!lua_isfunction(L, -1)) {
        lua_pop(L, 3);
        return false;
    }

    lua_replace(L, -3);
    lua_pop(L, 1);
    return true;
}

void ScriptedModifierKind3D::checkFunction(int table, const char* field, bool required) const {
    lua_State* L = main;
    const int type = lua_getfield(L, table, field);
    lua_pop(L, 1);
    if (type == LUA_TFUNCTION || (type == LUA_TNIL && !required)) {
        return;
    }

    if (required) {
        throw std::invalid_argument(std::format("The modifier that the kind of skeleton modifier \"{}\" made needs the function \"{}\".", name, field));
    }

    throw std::invalid_argument(std::format("The field \"{}\" of the modifier that the kind of skeleton modifier \"{}\" made needs a function or nil.", field, name));
}

} // namespace haylen::lua::animation3d
