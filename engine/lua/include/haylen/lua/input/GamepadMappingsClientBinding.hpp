// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `732483f7bc13147f0e337837d708e882480935406ee432e5cc53ad7edf8a00ba`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/input/GamepadMappingsClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/GamepadsClient.hpp"

namespace haylen::lua::input {

// The client of the service `haylen.input.GamepadMappings` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The mappings that tell how gamepads label their face buttons from the USB ids of their maker and product, which plugins and the app add for gamepads whose system reports no layout of their buttons or reports a wrong one, such as a controller of a small maker. A gamepad that a mapping names takes its labels from the mapping added last that names it, before the labels that its system reports. A system that reports no USB ids of its gamepads, such as the GameController framework of Apple platforms, keeps its own labels.
class GamepadMappingsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.input.GamepadMappings";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"add", &add},
            {"remove", &remove},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::GamepadMappingsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto mapping = readInputGamepadMappingsMapping(L, 2);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            const auto result = client.add(mapping, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::input::GamepadMappingsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto mapping = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            client.remove(mapping);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::input::GamepadMappingsClient::Mapping readInputGamepadMappingsMapping(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::input::GamepadMappingsClient::Mapping result;
        lua_getfield(L, table, "vendor");
        if (!lua_isnil(L, -1)) {
            result.vendor = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "product");
        if (!lua_isnil(L, -1)) {
            result.product = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "labels");
        if (!lua_isnil(L, -1)) {
            result.labels = haylen::lua::Stack::read<haylen::platform::GamepadsClient::Labels>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::input
