// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `d36e76791e05360eac55ddac34d1e0c5a59ff1ccdc1a0fb7227c15376694913c`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/3d/graphics/BehaviorCall3DClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::graphics3d {

// The client of the interface `haylen.graphics3d.BehaviorCall3D` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. One run of a node of a behavior graph, through which its operation reads the inputs, writes the outputs and activates the flows, each by its place among the sockets of its kind that the operation declared. It stays valid for the call alone.
class BehaviorCall3DClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.graphics3d.BehaviorCall3D";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 12> methods{{
            {"getInput", &getInput},
            {"setOutput", &setOutput},
            {"follow", &follow},
            {"resume", &resume},
            {"delay", &delay},
            {"cancelDelays", &cancelDelays},
            {"getState", &getState},
            {"setState", &setState},
            {"getProperty", &getProperty},
            {"setProperty", &setProperty},
            {"getTime", &getTime},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getInput(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::graphics3d::BehaviorCall3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto input = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto result = client.getInput(input);
            pushGraphics3dBehaviorCall3DValue(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setOutput(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::graphics3d::BehaviorCall3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto output = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto value = readGraphics3dBehaviorCall3DValue(L, 3, storage);
            client.setOutput(output, value);
            return 0;
        });
        // clang-format on
    }

    static int follow(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::graphics3d::BehaviorCall3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto flow = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            client.follow(flow);
            return 0;
        });
        // clang-format on
    }

    static int resume(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::graphics3d::BehaviorCall3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto step = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            client.resume(step);
            return 0;
        });
        // clang-format on
    }

    static int delay(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::graphics3d::BehaviorCall3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto flow = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto seconds = haylen::lua::Stack::read<double>(L, 3);
            const auto result = client.delay(flow, seconds);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int cancelDelays(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::graphics3d::BehaviorCall3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.cancelDelays();
            return 0;
        });
        // clang-format on
    }

    static int getState(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::graphics3d::BehaviorCall3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto index = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto result = client.getState(index);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setState(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::graphics3d::BehaviorCall3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto index = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto value = haylen::lua::Stack::read<std::int64_t>(L, 3);
            client.setState(index, value);
            return 0;
        });
        // clang-format on
    }

    static int getProperty(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::graphics3d::BehaviorCall3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto pointer = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.getProperty(pointer);
            pushGraphics3dBehaviorCall3DValue(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setProperty(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::graphics3d::BehaviorCall3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto pointer = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto value = readGraphics3dBehaviorCall3DValue(L, 3, storage);
            client.setProperty(pointer, value);
            return 0;
        });
        // clang-format on
    }

    static int getTime(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::graphics3d::BehaviorCall3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getTime();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushF64List(lua_State* L, std::span<const double> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, items[position]);
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushGraphics3dBehaviorCall3DValue(lua_State* L, const haylen::graphics3d::BehaviorCall3DClient::Value& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.type);
        lua_setfield(L, -2, "type");
        pushF64List(L, value.numbers);
        lua_setfield(L, -2, "numbers");
        haylen::lua::Stack::push(L, value.reference);
        lua_setfield(L, -2, "reference");
    }

    [[nodiscard]] static std::span<const double> readF64List(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<double> items = storage.makeItems<double>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            items[position] = haylen::lua::Stack::read<double>(L, -1);
            lua_pop(L, 1);
        }
        return items;
    }

    [[nodiscard]] static haylen::graphics3d::BehaviorCall3DClient::Value readGraphics3dBehaviorCall3DValue(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::graphics3d::BehaviorCall3DClient::Value result;
        lua_getfield(L, table, "type");
        if (!lua_isnil(L, -1)) {
            result.type = haylen::lua::Stack::read<haylen::graphics3d::BehaviorCall3DClient::ValueType>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "numbers");
        if (!lua_isnil(L, -1)) {
            result.numbers = readF64List(L, -1, storage);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "reference");
        if (!lua_isnil(L, -1)) {
            result.reference = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::graphics3d
