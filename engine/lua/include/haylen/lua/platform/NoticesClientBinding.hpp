// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `0244f3a27d9cca9bc5c8fbc91c35d01e6b06aeaecdfc38eadc41ca9027bd206d`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/ContractStruct.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/NoticesClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.Notices` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The notices that the product of the app carries in its folder `licenses/`: the index `haylen-licenses.json`, which lists every license by the name of its software, its SPDX name and its file, and the texts that it lists.
class NoticesClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.Notices";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"read", &read},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int read(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NoticesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto file = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto contents = haylen::lua::ContractValues::readCallback(L, 3, &pushCPlatformNoticesContents, storage);
            storage.handCallbacks();
            client.read(file, contents);
            return 0;
        });
        // clang-format on
    }

    static void pushCPlatformNoticesContents(lua_State* L, const void* value) {
        pushPlatformNoticesContents(L, haylen::core::ContractStruct::read<haylen::platform::NoticesClient::Contents>(value));
    }

    static void pushPlatformNoticesContents(lua_State* L, const haylen::platform::NoticesClient::Contents& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.text);
        lua_setfield(L, -2, "text");
        haylen::lua::Stack::push(L, value.code);
        lua_setfield(L, -2, "code");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }
};

} // namespace haylen::lua::platform
