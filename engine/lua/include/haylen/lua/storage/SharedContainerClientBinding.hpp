// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `29d68d3c4ed35747a3e8c9635c8a59f0dcf03d35a150fdf52704e14c03c14351`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/storage/SharedContainerClient.hpp"

namespace haylen::lua::storage {

// The client of the service `haylen.storage.SharedContainer` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The folders of the app groups, which the apps of one developer and their extensions, such as a widget, share, so each reads what the others wrote. The runtime of every platform provides it: the container of the application group on Apple platforms, a folder of the app that its own extensions and services share on Android, a folder of each group under the data folder of the user on Windows and Linux, which every app of the user that names the group shares, and a database of each group in the origin of the page on the web, which the apps of one site share.
class SharedContainerClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.storage.SharedContainer";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"getFolder", &getFolder},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getFolder(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::storage::SharedContainerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto group = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.getFolder(group);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::storage
