// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `dd7abeb011ee8d7ac48b3bca9d59316d64982bf50db959e8e357c36ecb50293f`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/ProcessClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::core {

// The client of the service `haylen.core.Process` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The process that plays the apps, which outlives every engine that it makes.
class ProcessClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.core.Process";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"exit", &exit},
            {"holdEngine", &holdEngine},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int exit(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::ProcessClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto status = haylen::lua::Stack::read<std::int32_t>(L, 2);
            const auto reason = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            client.exit(status, reason);
            return 0;
        });
        // clang-format on
    }

    static int holdEngine(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::ProcessClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto reason = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            client.holdEngine(reason, owner);
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::core
