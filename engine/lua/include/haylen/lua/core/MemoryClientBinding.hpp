// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `96dacaf8ed1096ba9cd62f3dfaed115f68943e2a2dbf3fa35e7894c4cfbb7e59`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/MemoryClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::core {

// The client of the service `haylen.core.Memory` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The accounting of the memory that plugins allocate themselves, which the memory budget and the statistics of the engine count.
class MemoryClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.core.Memory";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"track", &track},
            {"getUsage", &getUsage},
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

    static void pushCoreMemoryUsage(lua_State* L, const haylen::core::MemoryClient::Usage& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.bytes);
        lua_setfield(L, -2, "bytes");
        haylen::lua::Stack::push(L, value.peak);
        lua_setfield(L, -2, "peak");
    }
};

} // namespace haylen::lua::core
