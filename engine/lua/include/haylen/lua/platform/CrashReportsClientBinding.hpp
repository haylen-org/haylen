// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `9402f4774bedaf7cfb4625c2921df33ad5378f6ad4c6a1d04982d30cceff33a8`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/CrashReportsClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.CrashReports` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The native crashes of the process, which the runtime of the platform catches into a small JSON report that the next start of the app reads. A report holds the reason of the crash and the context that the frame thread published last, and the crash then goes on to the handler that was there before, so the crash reporters of the system and of plugins still see the real crash.
class CrashReportsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.CrashReports";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"setReport", &setReport},
            {"getContextRoom", &getContextRoom},
            {"setContext", &setContext},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int setReport(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::CrashReportsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto path = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            client.setReport(path);
            return 0;
        });
        // clang-format on
    }

    static int getContextRoom(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::CrashReportsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getContextRoom();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setContext(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::CrashReportsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto json = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            client.setContext(json);
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::platform
