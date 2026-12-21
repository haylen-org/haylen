#include "input/UserBinding.hpp"

#include <lua.hpp>

#include <format>
#include <memory>
#include <stdexcept>

#include "haylen/core/Engine.hpp"
#include "haylen/input/ActionMap.hpp"
#include "haylen/input/ActionMaps.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/Users.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "input/ActionMapBinding.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::input {

haylen::input::Users& UserBinding::getUsers(lua_State* L) {
    return lua::Runtime::getEngine(L).getService<haylen::input::ActionMaps>().getUsers();
}

const haylen::input::Users::User& UserBinding::requireUser(lua_State* L) {
    const std::uint32_t user = lua::Userdata::check<Handle>(L, 1).id;
    const haylen::input::Users::User* found = getUsers(L).findUser(user);
    if (found == nullptr) {
        throw std::invalid_argument(std::format("The user {} was removed or its owner ended.", user));
    }

    return *found;
}

void UserBinding::push(lua_State* L, std::uint32_t id) {
    lua::Userdata::emplace<Handle>(L, Handle{.id = id});
}

// Adds a user with `addUser({keyboard, mouse, gamepad, virtual, virtualPrefix, actions, owner})`, which pairs only the devices that the options name and reads its actions from the document or file of `actions`.
int UserBinding::addUser(lua_State* L) {
    haylen::input::ActionMap::Devices devices{.keyboard = false, .mouse = false, .gamepads = haylen::input::ActionMap::Devices::Gamepads::None, .gamepad = 0, .virtualControls = false, .virtualPrefix = {}};
    int owner = 0;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        const lua::Options fields(L, 1, {ActionMapBinding::kDeviceOptions, kUserOptions});
        ActionMapBinding::readDevices(L, fields, 1, devices);
        if (lua_getfield(L, 1, "owner") != LUA_TNIL) {
            lua::Owners::checkOwner(L, -1);
            owner = lua_gettop(L);
        } else {
            lua_pop(L, 1);
        }
    }

    if (owner == 0) {
        owner = lua::Owners::pushDefault(L);
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const std::shared_ptr<haylen::input::ActionMap> map = engine.getService<haylen::input::ActionMaps>().create(devices);
    if (!lua_isnoneornil(L, 1) && lua_getfield(L, 1, "actions") != LUA_TNIL) {
        ActionMapBinding::load(L, *map, lua_gettop(L));
    }

    const haylen::core::Lifetime lifetime = owner != 0 ? lua::Owners::getLifetime(L, owner) : haylen::core::Lifetime();
    const std::uint32_t added = getUsers(L).add(map, engine.getService<haylen::input::Input>(), lifetime).id;
    push(L, added);
    return 1;
}

// Returns the users in the order they were added.
int UserBinding::users(lua_State* L) {
    const haylen::input::Users& registry = getUsers(L);
    lua_createtable(L, static_cast<int>(registry.getUsers().size()), 0);
    lua_Integer slot = 1;
    for (const haylen::input::Users::User& user : registry.getUsers()) {
        push(L, user.id);
        lua_rawseti(L, -2, slot++);
    }

    return 1;
}

// Returns the user that holds the gamepad of an index from 1, or nil while no user holds it.
int UserBinding::gamepadUser(lua_State* L) {
    const lua_Integer index = luaL_checkinteger(L, 1);
    luaL_argcheck(L, index >= 1 && index <= static_cast<lua_Integer>(haylen::input::Input::kMaxGamepads), 1, "gamepad index out of range");
    const haylen::input::Users::User* user = getUsers(L).findGamepadUser(static_cast<std::size_t>(index - 1));
    if (user == nullptr) {
        lua_pushnil(L);
        return 1;
    }

    push(L, user->id);
    return 1;
}

int UserBinding::id(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<Handle>(L, 1).id));
    return 1;
}

int UserBinding::actions(lua_State* L) {
    const haylen::input::Users::User& found = requireUser(L);
    lua::Userdata::emplace<haylen::input::ActionMap>(L, found.actions);
    return 1;
}

int UserBinding::devices(lua_State* L) {
    const haylen::input::Users::User& found = requireUser(L);
    ActionMapBinding::pushDevices(L, found.actions->getDevices());
    return 1;
}

// Pairs the user with the devices of `user.devices = {keyboard, mouse, gamepad, virtual, virtualPrefix}`, which replace every device it held.
int UserBinding::pair(lua_State* L) {
    const std::uint32_t user = lua::Userdata::check<Handle>(L, 1).id;
    luaL_checktype(L, 3, LUA_TTABLE);
    const lua::Options fields(L, 3, {ActionMapBinding::kDeviceOptions});
    haylen::input::ActionMap::Devices devices{.keyboard = false, .mouse = false, .gamepads = haylen::input::ActionMap::Devices::Gamepads::None, .gamepad = 0, .virtualControls = false, .virtualPrefix = {}};
    ActionMapBinding::readDevices(L, fields, 3, devices);
    getUsers(L).pair(user, devices, lua::Runtime::getEngine(L).getService<haylen::input::Input>());
    return 0;
}

int UserBinding::lost(lua_State* L) {
    const haylen::input::Users::User& found = requireUser(L);
    lua::Stack::push(L, found.lost);
    return 1;
}

int UserBinding::remove(lua_State* L) {
    getUsers(L).remove(lua::Userdata::check<Handle>(L, 1).id);
    return 0;
}

void UserBinding::install(lua_State* L) {
    lua::ClassBuilder<Handle>(L).property("id", &id).property("actions", &lua::Binding::native<&actions>).property("devices", &lua::Binding::native<&devices>, &lua::Binding::native<&pair>).property("lost", &lua::Binding::native<&lost>).function("remove", &remove).install();
}

void UserBinding::addFunctions(lua_State* L) {
    const luaL_Reg functions[] = {
        {"addUser", &lua::Binding::native<&addUser>},
        {"users", &users},
        {"gamepadUser", &gamepadUser},
        {nullptr, nullptr},
    };
    luaL_setfuncs(L, functions, 0);
}

} // namespace haylen::lua::input
