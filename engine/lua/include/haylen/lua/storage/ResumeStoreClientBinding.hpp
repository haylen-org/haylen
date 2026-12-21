// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `a2198ab7c3f46bfa212f38420f618e8575e930e21671140ac25c8027370a47c8`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/storage/ResumeStoreClient.hpp"

namespace haylen::lua::storage {

// The client of the service `haylen.storage.ResumeStore` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The state that brings the app back where it was after the system ended it in the background, as mobile systems do to free memory, in named sections such as `app`, which the scripts keep, and `navigation`, which the navigation of the interface keeps. The built-in store writes each section to the user storage when the app goes to the background and removes it when the app comes back or stops, and keeps it across a restart, so only a launch after the system ended the app, or a restart, finds it. A plugin that provides this service keeps the state elsewhere, such as in the storage of a platform.
class ResumeStoreClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.storage.ResumeStore";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"keep", &keep},
            {"getRestored", &getRestored},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int keep(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::ResumeStoreClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto section = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto value = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            client.keep(section, value);
            return 0;
        });
        // clang-format on
    }

    static int getRestored(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::ResumeStoreClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto section = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.getRestored(section);
            pushStorageResumeStoreRestored(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushStorageResumeStoreRestored(lua_State* L, const haylen::storage::ResumeStoreClient::Restored& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.value);
        lua_setfield(L, -2, "value");
        haylen::lua::Stack::push(L, value.age);
        lua_setfield(L, -2, "age");
    }
};

} // namespace haylen::lua::storage
