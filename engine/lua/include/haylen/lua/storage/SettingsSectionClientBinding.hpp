// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `1d40c135022bc58dfd6a05e2a64daeef6a51f575fb5818ddfbb06b2d4ae89ec3`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/storage/SettingsSectionClient.hpp"

namespace haylen::lua::storage {

// The client of the interface `haylen.storage.SettingsSection` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A section of the settings that a subsystem or a plugin keeps for the person in the preferences of the app, under one key, such as the volumes of the audio buses. The section turns its state into JSON and back itself, so the storage knows nothing of it.
class SettingsSectionClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.storage.SettingsSection";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"capture", &capture},
            {"apply", &apply},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int capture(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::SettingsSectionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto stored = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.capture(stored);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int apply(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::SettingsSectionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto stored = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            client.apply(stored);
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::storage
