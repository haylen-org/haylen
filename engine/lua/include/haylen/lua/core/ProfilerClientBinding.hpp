// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `776d3d1da8decb47fc0399ac62ddc70f8f5bdb33e0f57934b03a64cb11dd9af3`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/ContractStruct.hpp"
#include "haylen/core/ProfilerClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::core {

// The client of the service `haylen.core.Profiler` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The profiler of the frame thread, whose zones the statistics of the engine show and whose sinks receive every zone that closes, such as a profiler of a plugin that sends them to a tool.
class ProfilerClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.core.Profiler";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"beginZone", &beginZone},
            {"endZone", &endZone},
            {"addSink", &addSink},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int beginZone(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::ProfilerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            client.beginZone(name);
            return 0;
        });
        // clang-format on
    }

    static int endZone(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::ProfilerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.endZone();
            return 0;
        });
        // clang-format on
    }

    static int addSink(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::ProfilerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto sink = haylen::lua::ContractValues::readCallback(L, 2, &pushCCoreProfilerZone, storage);
            const auto options = readCoreProfilerSinkOptions(L, 3);
            storage.handCallbacks();
            client.addSink(sink, options);
            return 0;
        });
        // clang-format on
    }

    static void pushCCoreProfilerZone(lua_State* L, const void* value) {
        pushCoreProfilerZone(L, haylen::core::ContractStruct::read<haylen::core::ProfilerClient::Zone>(value));
    }

    static void pushCoreProfilerZone(lua_State* L, const haylen::core::ProfilerClient::Zone& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::Stack::push(L, value.depth);
        lua_setfield(L, -2, "depth");
        haylen::lua::Stack::push(L, value.start);
        lua_setfield(L, -2, "start");
        haylen::lua::Stack::push(L, value.seconds);
        lua_setfield(L, -2, "seconds");
    }

    [[nodiscard]] static haylen::core::ProfilerClient::SinkOptions readCoreProfilerSinkOptions(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::core::ProfilerClient::SinkOptions result;
        haylen::lua::ContractValues::readField(L, table, "owner", [&] { result.owner = haylen::lua::ContractValues::readOwner(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::core
