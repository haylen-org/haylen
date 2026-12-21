// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `dabae27bb4aa504a24605792b569994055d6690c375be7fe630e10e5465beb5e`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/BackgroundHoldsClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.BackgroundHolds` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The time that a platform which suspends apps in the background gives an app to finish what it started, such as the writes of the storage when the app goes to the background or stops. While any hold lasts, the platform keeps the process running in the background as far as its system allows, through the API that the system offers for it, and the system may end that time first, which the hold hears.
class BackgroundHoldsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.BackgroundHolds";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"hold", &hold},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int hold(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::BackgroundHoldsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto expired = haylen::lua::ContractValues::readCallback(L, 2, &pushCPlatformBackgroundHoldsExpired);
            const auto options = readPlatformBackgroundHoldsOptions(L, 3, storage);
            const auto result = client.hold(expired, options);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.platform.BackgroundHold");
            return 1;
        });
        // clang-format on
    }

    static void pushCPlatformBackgroundHoldsExpired(lua_State* L, const void* value) {
        pushPlatformBackgroundHoldsExpired(L, haylen::platform::BackgroundHoldsClient::Expired::fromC(*static_cast<const HaylenPlatformBackgroundHoldsExpired*>(value)));
    }

    static void pushPlatformBackgroundHoldsExpired(lua_State* L, const haylen::platform::BackgroundHoldsClient::Expired& value) {
        lua_createtable(L, 0, 1);
        haylen::lua::Stack::push(L, value.reason);
        lua_setfield(L, -2, "reason");
    }

    [[nodiscard]] static haylen::platform::BackgroundHoldsClient::Options readPlatformBackgroundHoldsOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::BackgroundHoldsClient::Options result;
        lua_getfield(L, table, "owner");
        if (!lua_isnil(L, -1)) {
            result.owner = haylen::lua::ContractValues::readOwner(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "reason");
        if (!lua_isnil(L, -1)) {
            result.reason = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::platform
