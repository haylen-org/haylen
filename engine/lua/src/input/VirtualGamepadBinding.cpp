#include "input/VirtualGamepadBinding.hpp"

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <format>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/input/GamepadAxis.hpp"
#include "haylen/input/GamepadButton.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/platform/GamepadLabels.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::input {

haylen::input::Gamepads& VirtualGamepadBinding::getGamepads(lua_State* L) {
    return lua::Runtime::getEngine(L).getService<haylen::input::Gamepads>();
}

std::uint64_t VirtualGamepadBinding::requireGamepad(lua_State* L) {
    const std::uint64_t id = lua::Userdata::check<Handle>(L, 1).id;
    if (!getGamepads(L).contains(id)) {
        throw std::invalid_argument("The virtual gamepad was removed or its owner ended.");
    }

    return id;
}

// Adds a gamepad with `addGamepad({name, labels, onRumble, owner})`, which the app reads as a gamepad from the next frame on, where `onRumble(rumble)` hears the `{low, high, duration}` of the rumbles that the app sends it and the end of the owner removes it.
int VirtualGamepadBinding::addGamepad(lua_State* L) {
    haylen::input::Gamepads::Virtual gamepad{.name = "Virtual Gamepad", .labels = haylen::platform::GamepadLabels::Unknown, .rumble = {}};
    const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kAddOptions});
    if (fields) {
        fields->read("name", gamepad.name);
        fields->read("labels", gamepad.labels);
    }

    const int owner = lua::Owners::pushOwner(L, fields);
    if (fields && lua_getfield(L, 1, "onRumble") != LUA_TNIL) {
        const auto function = std::make_shared<lua::Owners::Function>(L, lua_gettop(L), owner);
        lua_State* main = lua::Runtime::getMainThread(L);
        // clang-format off
        gamepad.rumble = [function, main](const haylen::platform::Rumble& rumble) {
            if (!function->push(main)) {
                return;
            }

            lua_createtable(main, 0, 3);
            lua::Stack::push(main, rumble.low);
            lua_setfield(main, -2, "low");
            lua::Stack::push(main, rumble.high);
            lua_setfield(main, -2, "high");
            lua::Stack::push(main, rumble.duration);
            lua_setfield(main, -2, "duration");
            lua::Runtime::protectedCall(main, 1, 0);
        };
        // clang-format on
    }

    const haylen::core::Lifetime lifetime = owner != 0 ? lua::Owners::getLifetime(L, owner) : haylen::core::Lifetime();
    const std::uint64_t id = getGamepads(L).add(std::move(gamepad), lifetime);
    lua::Userdata::emplace<Handle>(L, Handle{.id = id});
    lua::Owners::hold(L, owner);
    return 1;
}

// Writes the whole state of the gamepad with `gamepad:write({buttons, axes})`, where `buttons` holds the buttons that are down by name, such as `{south = true}`, and `axes` the axes by name, such as `{leftX = -1}`, and every button or axis that the state leaves out is up or at 0.
int VirtualGamepadBinding::write(lua_State* L) {
    const std::uint64_t id = lua::Userdata::check<Handle>(L, 1).id;
    luaL_checktype(L, 2, LUA_TTABLE);
    haylen::input::Gamepads::State state;
    // clang-format off
    lua::Table::readFields(L, 2, kStateFields, {}, [L, &state](std::string_view key) {
        if (key == "buttons") {
            readButtons(L, state);
        } else {
            readAxes(L, state);
        }
    });
    // clang-format on

    if (!getGamepads(L).write(id, state)) {
        throw std::invalid_argument("The virtual gamepad was removed or its owner ended, so it takes no state.");
    }

    return 0;
}

int VirtualGamepadBinding::remove(lua_State* L) {
    getGamepads(L).remove(requireGamepad(L));
    return 0;
}

// The gamepad of `haylen.input` that the virtual gamepad is, from 1, or nil until the next frame and while every gamepad is taken.
int VirtualGamepadBinding::index(lua_State* L) {
    const std::optional<std::size_t> found = getGamepads(L).findGamepad(requireGamepad(L));
    if (!found) {
        lua_pushnil(L);
        return 1;
    }

    lua_pushinteger(L, static_cast<lua_Integer>(*found + 1));
    return 1;
}

void VirtualGamepadBinding::readButtons(lua_State* L, haylen::input::Gamepads::State& state) {
    lua::Table::requireType(L, "buttons", LUA_TTABLE);
    const int table = lua_gettop(L);
    lua_pushnil(L);
    while (lua_next(L, table) != 0) {
        const std::string_view name = lua_type(L, -2) == LUA_TSTRING ? lua::Stack::read<std::string_view>(L, -2) : std::string_view();
        const std::optional<haylen::input::GamepadButton> button = haylen::core::EnumNames<haylen::input::GamepadButton>::fromName(name);
        if (!button) {
            throw std::invalid_argument(std::format("A gamepad has no button \"{}\". Name the buttons as \"input.gamepadDown\" does, such as \"south\" or \"dpadUp\".", name));
        }

        if (!lua_isboolean(L, -1)) {
            throw std::invalid_argument(std::format("The button \"{}\" of a virtual gamepad is true while it is down and false while it is up.", name));
        }

        state.buttons[static_cast<std::size_t>(*button)] = lua_toboolean(L, -1) != 0;
        lua_pop(L, 1);
    }
}

void VirtualGamepadBinding::readAxes(lua_State* L, haylen::input::Gamepads::State& state) {
    lua::Table::requireType(L, "axes", LUA_TTABLE);
    const int table = lua_gettop(L);
    lua_pushnil(L);
    while (lua_next(L, table) != 0) {
        const std::string_view name = lua_type(L, -2) == LUA_TSTRING ? lua::Stack::read<std::string_view>(L, -2) : std::string_view();
        const std::optional<haylen::input::GamepadAxis> axis = haylen::core::EnumNames<haylen::input::GamepadAxis>::fromName(name);
        if (!axis) {
            throw std::invalid_argument(std::format("A gamepad has no axis \"{}\". Name the axes as \"input.gamepadAxis\" does, such as \"leftX\" or \"rightTrigger\".", name));
        }

        if (lua_type(L, -1) != LUA_TNUMBER) {
            throw std::invalid_argument(std::format("The axis \"{}\" of a virtual gamepad is a number.", name));
        }

        state.axes[static_cast<std::size_t>(*axis)] = static_cast<float>(lua_tonumber(L, -1));
        lua_pop(L, 1);
    }
}

void VirtualGamepadBinding::install(lua_State* L) {
    lua::ClassBuilder<Handle>(L).function("write", &lua::Binding::native<&write>).function("remove", &lua::Binding::native<&remove>).property("index", &lua::Binding::native<&index>).install();
}

void VirtualGamepadBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"addGamepad", &lua::Binding::native<&addGamepad>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

} // namespace haylen::lua::input
