// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `f501142d448cb7f1d76f12a7b388e904396f0de7d43753d6d43855697198fe62`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/WebTransportConnectionClient.hpp"

namespace haylen::lua::platform {

// The client of the interface `haylen.platform.WebTransportConnection` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. One connection of `haylen.platform.WebTransports`, which writes on the frame thread. The one who opened it lets it go once with `release`, which closes the session without reporting anything more, so the server hears it close, and no call reaches it after that.
class WebTransportConnectionClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.WebTransportConnection";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"write", &write},
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int write(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WebTransportConnectionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto stream = haylen::lua::Stack::read<haylen::platform::WebTransportConnectionClient::Stream>(L, 2);
            const auto data = haylen::lua::ContractValues::readBytes(L, 3, storage);
            client.write(stream, data);
            return 0;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WebTransportConnectionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::platform
