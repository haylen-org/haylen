// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `a5d088ad2359b95c5d9714bf39bb13aa3e517327a4507650c6b713da978a5333`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/LinksClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.Links` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The links of a platform that starts a new process of the app for every link, as Windows and Linux do, whose new process hands its link to the instance of the app that runs.
class LinksClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.Links";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"forward", &forward},
            {"listen", &listen},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int forward(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::LinksClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto identifier = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto url = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto result = client.forward(identifier, url);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int listen(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::LinksClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto identifier = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            client.listen(identifier);
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::platform
