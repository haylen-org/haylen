#include "input/UserBinding.hpp"

#include <array>
#include <lua.hpp>
#include <optional>

#include <format>
#include <memory>
#include <stdexcept>
#include <utility>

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

haylen::input::Users::Pairing UserBinding::readPairing(lua_State* L, const lua::Options& fields, int index) {
    using Gamepads = haylen::input::ActionMap::Devices::Gamepads;
    haylen::input::ActionMap::Devices devices{.keyboard = false, .mouse = false, .gamepads = Gamepads::None, .virtualControls = false};
    ActionMapBinding::readDevices(L, fields, index, devices);
    return {
        .keyboard = devices.keyboard,
        .mouse = devices.mouse,
        .gamepad = devices.gamepads == Gamepads::One ? std::optional(devices.gamepad) : std::nullopt,
        .virtualControls = devices.virtualControls,
        .virtualPrefix = std::move(devices.virtualPrefix),
    };
}

void UserBinding::push(lua_State* L, std::uint32_t id) {
    lua::Userdata::emplace<Handle>(L, Handle{.id = id});
}

// Adds a user with `addUser({keyboard, mouse, gamepad, virtual, virtualPrefix, actions, owner})`, which pairs only the devices that the options name and reads its actions from the document or file of `actions`.
int UserBinding::addUser(lua_State* L) {
    const std::optional<lua::Options> fields = lua::Options::find(L, 1, {ActionMapBinding::kDeviceOptions, kUserOptions});
    const haylen::input::Users::Pairing pairing = fields ? readPairing(L, *fields, 1) : haylen::input::Users::Pairing{};

    const int owner = lua::Owners::pushOwner(L, fields);

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const std::shared_ptr<haylen::input::ActionMap> map = engine.getService<haylen::input::ActionMaps>().create({});
    if (!lua_isnoneornil(L, 1) && lua_getfield(L, 1, "actions") != LUA_TNIL) {
        ActionMapBinding::load(L, *map, lua_gettop(L));
    }

    const haylen::core::Lifetime lifetime = owner != 0 ? lua::Owners::getLifetime(L, owner) : haylen::core::Lifetime();
    const std::uint32_t added = getUsers(L).add(map, pairing, engine.getService<haylen::input::Input>(), lifetime).id;
    push(L, added);
    lua::Owners::hold(L, owner);
    return 1;
}

// Returns the users in the order they were added, without those whose owner ended since the last frame.
int UserBinding::users(lua_State* L) {
    const haylen::input::Users& registry = getUsers(L);
    lua_createtable(L, static_cast<int>(registry.getUsers().size()), 0);
    lua_Integer slot = 1;
    for (const haylen::input::Users::User& user : registry.getUsers()) {
        if (registry.findUser(user.id) != nullptr) {
            push(L, user.id);
            lua_rawseti(L, -2, slot++);
        }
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
    getUsers(L).pair(user, readPairing(L, fields, 3), lua::Runtime::getEngine(L).getService<haylen::input::Input>());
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
    lua::ClassBuilder<Handle>(L).property("id", &lua::Binding::native<&id>).property("actions", &lua::Binding::native<&actions>).property("devices", &lua::Binding::native<&devices>, &lua::Binding::native<&pair>).property("lost", &lua::Binding::native<&lost>).function("remove", &lua::Binding::native<&remove>).install();
}

void UserBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"addUser", &lua::Binding::native<&addUser>},
        {"users", &lua::Binding::native<&users>},
        {"gamepadUser", &lua::Binding::native<&gamepadUser>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

} // namespace haylen::lua::input
