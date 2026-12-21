// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `d9572680eb2ed8201e00a449254b09f51b5ad339e7572d3570cadf8413dbdc0c`.
#pragma once

#include <lua.hpp>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/BackgroundHoldClient.hpp"
#include "haylen/platform/BackgroundHoldsClient.hpp"
#include "haylen/platform/BackgroundHoldsProvider.hpp"

namespace haylen::lua::platform {

// The provider of the service `haylen.platform.BackgroundHolds` that a Lua table gives, calling the method of the table with the name of each function. The time that a platform which suspends apps in the background gives an app to finish what it started, such as the writes of the storage when the app goes to the background or stops. While any hold lasts, the platform keeps the process running in the background as far as its system allows, through the API that the system offers for it, and the system may end that time first, which the hold hears.
class ScriptedBackgroundHolds final : public haylen::platform::BackgroundHoldsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedBackgroundHolds() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.BackgroundHolds";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] haylen::platform::BackgroundHoldClient hold(HaylenCallback expired, const haylen::platform::BackgroundHoldsClient::Options& options) override {
        haylen::platform::BackgroundHoldClient result{};
        // clang-format off
        runMethod("hold", [&](lua_State* L) {
            haylen::lua::ContractValues::pushCallback(L, expired, &callPlatformBackgroundHoldsExpired);
            pushPlatformBackgroundHoldsOptions(L, options);
            callMethod(L, 2, 1);
            result = readPlatformBackgroundHoldObject(L, -1);
        });
        // clang-format on
        return result;
    }

  private:
    static void callPlatformBackgroundHoldsExpired(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::platform::BackgroundHoldsClient::Expired value = readPlatformBackgroundHoldsExpired(L, index, storage);
        const HaylenPlatformBackgroundHoldsExpired converted = haylen::platform::BackgroundHoldsClient::Expired::toC(value);
        callback.invoke(converted.header);
    }

    static void pushPlatformBackgroundHoldsOptions(lua_State* L, const haylen::platform::BackgroundHoldsClient::Options& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::ContractValues::pushOwner(L, value.owner);
        lua_setfield(L, -2, "owner");
        haylen::lua::Stack::push(L, value.reason);
        lua_setfield(L, -2, "reason");
    }

    [[nodiscard]] static haylen::platform::BackgroundHoldClient readPlatformBackgroundHoldObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.platform.BackgroundHold", object)) {
            return haylen::platform::BackgroundHoldClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.platform.BackgroundHold", false);
        return haylen::platform::BackgroundHoldClient();
    }

    [[nodiscard]] static haylen::platform::BackgroundHoldsClient::Expired readPlatformBackgroundHoldsExpired(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::BackgroundHoldsClient::Expired result;
        lua_getfield(L, table, "reason");
        if (!lua_isnil(L, -1)) {
            result.reason = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::platform
