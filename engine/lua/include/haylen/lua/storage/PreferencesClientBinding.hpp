// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `7716270652821488c5a3335683cfbb687edb4a05d8daeb58dc31657fa4e96af9`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/storage/PreferencesClient.hpp"

namespace haylen::lua::storage {

// The client of the service `haylen.storage.Preferences` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The preferences of the app, one JSON object whose keys are dotted paths into nested objects, such as `audio.volume.music`. Changes reach the disk when the app goes to the background and when it stops, on the I/O pool.
class PreferencesClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.storage.Preferences";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"get", &get},
            {"set", &set},
            {"remove", &remove},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int get(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::PreferencesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto key = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.get(key);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int set(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::PreferencesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto key = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto value = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            client.set(key, value);
            return 0;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::PreferencesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto key = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.remove(key);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::storage
