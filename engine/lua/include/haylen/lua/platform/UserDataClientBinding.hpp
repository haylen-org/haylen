// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `aa14decc85b017d4a90c2a2ae833502f5351b02defc12f0a2fceb043597db280`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/UserDataClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.UserData` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The folders where the platform keeps the files of each app, which the runtime of every platform provides and the storage of the engine reads and writes.
class UserDataClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.UserData";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 5> methods{{
            {"getDirectory", &getDirectory},
            {"getCacheDirectory", &getCacheDirectory},
            {"persist", &persist},
            {"getRefusal", &getRefusal},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getDirectory(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::UserDataClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto identifier = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.getDirectory(identifier);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getCacheDirectory(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::UserDataClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto identifier = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.getCacheDirectory(identifier);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int persist(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::UserDataClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.persist();
            return 0;
        });
        // clang-format on
    }

    static int getRefusal(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::UserDataClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getRefusal();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::platform
