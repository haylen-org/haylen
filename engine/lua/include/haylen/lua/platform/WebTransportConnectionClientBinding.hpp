// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `f9784c3bf17d689a18c670998e4a688677476e856f00b9d6065d51edec7e40fc`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/WebTransportConnectionClient.hpp"

namespace haylen::lua::platform {

// The client of the interface `haylen.platform.WebTransportConnection` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. One connection of `haylen.platform.WebTransports`, one session with its streams and its datagrams, which writes on the frame thread. The one who opened it lets it go once with `release`, also from inside its events, which closes the session without reporting anything more, so the server hears it close, and no call reaches it after that.
class WebTransportConnectionClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.WebTransportConnection";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 9> methods{{
            {"openStream", &openStream},
            {"write", &write},
            {"finishStream", &finishStream},
            {"resetStream", &resetStream},
            {"sendDatagram", &sendDatagram},
            {"getBufferedAmount", &getBufferedAmount},
            {"close", &close},
            {"release", &release},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int openStream(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WebTransportConnectionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto options = readPlatformWebTransportConnectionStreamOptions(L, 2);
            const auto result = client.openStream(options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int write(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WebTransportConnectionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto stream = haylen::lua::Stack::read<std::int64_t>(L, 2);
            const auto data = haylen::lua::ContractValues::readBytes(L, 3, storage);
            client.write(stream, data);
            return 0;
        });
        // clang-format on
    }

    static int finishStream(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WebTransportConnectionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto stream = haylen::lua::Stack::read<std::int64_t>(L, 2);
            client.finishStream(stream);
            return 0;
        });
        // clang-format on
    }

    static int resetStream(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WebTransportConnectionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto stream = haylen::lua::Stack::read<std::int64_t>(L, 2);
            const auto errorCode = haylen::lua::Stack::read<std::uint32_t>(L, 3);
            client.resetStream(stream, errorCode);
            return 0;
        });
        // clang-format on
    }

    static int sendDatagram(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WebTransportConnectionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto data = haylen::lua::ContractValues::readBytes(L, 2, storage);
            client.sendDatagram(data);
            return 0;
        });
        // clang-format on
    }

    static int getBufferedAmount(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WebTransportConnectionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getBufferedAmount();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int close(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WebTransportConnectionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto errorCode = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto reason = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            client.close(errorCode, reason);
            return 0;
        });
        // clang-format on
    }

    static int release(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::WebTransportConnectionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.release();
            haylen::lua::ContractValues::endObject(L, 1);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::platform::WebTransportConnectionClient::StreamOptions readPlatformWebTransportConnectionStreamOptions(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::WebTransportConnectionClient::StreamOptions result;
        haylen::lua::ContractValues::readField(L, table, "bidirectional", [&] { result.bidirectional = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::platform
