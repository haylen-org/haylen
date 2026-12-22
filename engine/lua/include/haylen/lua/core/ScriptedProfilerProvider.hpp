// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `1da2e8fe89cf9c571c8dc1eed9d417e860d37f5dabe3bd09fc67d27ae65829a3`.
#pragma once

#include <lua.hpp>
#include <string_view>

#include "haylen/core/ProfilerClient.hpp"
#include "haylen/core/ProfilerProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::core {

// The provider of the service `haylen.core.Profiler` that a Lua table gives, calling the method of the table with the name of each function. The profiler of the frame thread, whose zones the statistics of the engine show and whose sinks receive every zone that closes, such as a profiler of a plugin that sends them to a tool.
class ScriptedProfilerProvider final : public haylen::core::ProfilerProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedProfilerProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.core.Profiler";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    void beginZone(std::string_view name) override {
        // clang-format off
        runMethod("beginZone", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void endZone() override {
        // clang-format off
        runMethod("endZone", [&](lua_State* L) {
            callMethod(L, 0, 0);
        });
        // clang-format on
    }

    void addSink(HaylenCallback sink, const haylen::core::ProfilerClient::SinkOptions& options) override {
        // clang-format off
        runMethod("addSink", [&](lua_State* L) {
            haylen::lua::ContractValues::pushCallback(L, sink, &callCoreProfilerZone);
            pushCoreProfilerSinkOptions(L, options);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

  private:
    static void callCoreProfilerZone(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::core::ProfilerClient::Zone value = readCoreProfilerZone(L, index, storage);
        const HaylenCoreProfilerZone converted = haylen::core::ProfilerClient::Zone::toC(value);
        callback.invoke(converted.header);
    }

    static void pushCoreProfilerSinkOptions(lua_State* L, const haylen::core::ProfilerClient::SinkOptions& value) {
        lua_createtable(L, 0, 1);
        haylen::lua::ContractValues::pushOwner(L, value.owner);
        lua_setfield(L, -2, "owner");
    }

    [[nodiscard]] static haylen::core::ProfilerClient::Zone readCoreProfilerZone(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::core::ProfilerClient::Zone result;
        lua_getfield(L, table, "name");
        if (!lua_isnil(L, -1)) {
            result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "depth");
        if (!lua_isnil(L, -1)) {
            result.depth = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "start");
        if (!lua_isnil(L, -1)) {
            result.start = haylen::lua::Stack::read<double>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "seconds");
        if (!lua_isnil(L, -1)) {
            result.seconds = haylen::lua::Stack::read<double>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::core
