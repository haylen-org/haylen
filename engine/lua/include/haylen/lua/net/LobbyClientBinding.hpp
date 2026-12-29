// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `0f5f3287565d72b538cbd542554e0370d105131fde159346cd68ac83c3d59242`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/net/LobbyClient.hpp"

namespace haylen::lua::net {

// The client of the interface `haylen.net.Lobby` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The place of one player in a lobby of a matchmaker, where players meet before a match, which reports what happens to the lobby through the callback that `hostLobby` or `joinLobby` of its matchmaker took, on the frame thread. Once it entered, a lobby reports `ownerChanged` with its owner and `joined` with every member, its own player among them, before anything else. The one who opened it lets it go once with `release`, which leaves the lobby without reporting anything more, and no call reaches it after that.
class LobbyClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.net.Lobby";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 7> methods{{
            {"replaceData", &replaceData},
            {"replaceMemberData", &replaceMemberData},
            {"removeMember", &removeMember},
            {"transferOwnership", &transferOwnership},
            {"setLocked", &setLocked},
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int replaceData(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::LobbyClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto data = haylen::lua::VariantConverter::read(L, 2);
            client.replaceData(data);
            return 0;
        });
        // clang-format on
    }

    static int replaceMemberData(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::LobbyClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto data = haylen::lua::VariantConverter::read(L, 2);
            client.replaceMemberData(data);
            return 0;
        });
        // clang-format on
    }

    static int removeMember(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::LobbyClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto member = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            client.removeMember(member);
            return 0;
        });
        // clang-format on
    }

    static int transferOwnership(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::LobbyClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto member = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            client.transferOwnership(member);
            return 0;
        });
        // clang-format on
    }

    static int setLocked(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::LobbyClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto locked = haylen::lua::Stack::read<bool>(L, 2);
            client.setLocked(locked);
            return 0;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::LobbyClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            haylen::lua::ContractValues::endObject(L, 1);
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::net
