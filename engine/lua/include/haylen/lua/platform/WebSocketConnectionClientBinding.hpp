// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `0acbc7054a9e39a5f8889ca3d34d0e1135d88913ce50b3faa863afee78eff819`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/WebSocketConnectionClient.hpp"

namespace haylen::lua::platform {

// The client of the interface `haylen.platform.WebSocketConnection` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. One connection of `haylen.platform.WebSockets`, which sends on the frame thread. The one who opened it lets it go once with `release`, which ends the connection without reporting anything more, and no call reaches it after that.
class WebSocketConnectionClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.WebSocketConnection";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 5> methods{{
            {"send", &send},
            {"close", &close},
            {"getBufferedAmount", &getBufferedAmount},
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int send(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WebSocketConnectionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto data = haylen::lua::ContractValues::readBytes(L, 2, storage);
            const auto kind = haylen::lua::Stack::read<haylen::platform::WebSocketConnectionClient::MessageKind>(L, 3);
            client.send(data, kind);
            return 0;
        });
        // clang-format on
    }

    static int close(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WebSocketConnectionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto code = haylen::lua::Stack::read<std::int32_t>(L, 2);
            const auto reason = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            client.close(code, reason);
            return 0;
        });
        // clang-format on
    }

    static int getBufferedAmount(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WebSocketConnectionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getBufferedAmount();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WebSocketConnectionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            haylen::lua::ContractValues::endObject(L, 1);
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::platform
