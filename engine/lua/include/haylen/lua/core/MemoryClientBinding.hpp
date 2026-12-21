// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `66f5b056ead288aebfc55adc4d60f199bf9219c46026426b1b813e5018879877`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/MemoryClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::core {

// The client of the service `haylen.core.Memory` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The accounting of the memory that plugins allocate themselves by category, which the statistics of the engine show next to the memory of the engine.
class MemoryClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.core.Memory";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"track", &track},
            {"getUsage", &getUsage},
            {"listUsages", &listUsages},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int track(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::MemoryClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto category = haylen::lua::ContractValues::readName(L, 2);
            const auto bytes = haylen::lua::Stack::read<std::int64_t>(L, 3);
            client.track(category, bytes);
            return 0;
        });
        // clang-format on
    }

    static int getUsage(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::MemoryClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto category = haylen::lua::ContractValues::readName(L, 2);
            const auto result = client.getUsage(category);
            pushCoreMemoryUsage(L, result);
            return 1;
        });
        // clang-format on
    }

    static int listUsages(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::MemoryClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto usages = haylen::lua::ContractValues::readSink(L, 2, &pushCCoreMemoryCategory, storage);
            client.listUsages(usages);
            return 0;
        });
        // clang-format on
    }

    static void pushCCoreMemoryCategory(lua_State* L, const void* value) {
        pushCoreMemoryCategory(L, haylen::core::MemoryClient::Category::fromC(*static_cast<const HaylenCoreMemoryCategory*>(value)));
    }

    static void pushCoreMemoryCategory(lua_State* L, const haylen::core::MemoryClient::Category& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::ContractValues::pushName(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::Stack::push(L, value.bytes);
        lua_setfield(L, -2, "bytes");
        haylen::lua::Stack::push(L, value.peak);
        lua_setfield(L, -2, "peak");
    }

    static void pushCoreMemoryUsage(lua_State* L, const haylen::core::MemoryClient::Usage& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.bytes);
        lua_setfield(L, -2, "bytes");
        haylen::lua::Stack::push(L, value.peak);
        lua_setfield(L, -2, "peak");
    }
};

} // namespace haylen::lua::core
