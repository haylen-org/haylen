// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `af6e4371dcd939a5c25073849f84cb75139fb7bf7cdb8d7936cdd2f22df0425b`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/SystemClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.System` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. What the platform is and what the device and its operating system are, which the runtime of every platform provides.
class SystemClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.System";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 5> methods{{
            {"getName", &getName},
            {"getInfo", &getInfo},
            {"hasPointerDevice", &hasPointerDevice},
            {"hasKeyRepeats", &hasKeyRepeats},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getName(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SystemClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getName();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getInfo(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SystemClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getInfo();
            pushPlatformSystemInfo(L, result);
            return 1;
        });
        // clang-format on
    }

    static int hasPointerDevice(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SystemClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.hasPointerDevice();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int hasKeyRepeats(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SystemClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.hasKeyRepeats();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushPlatformSystemInfo(lua_State* L, const haylen::platform::SystemClient::Info& value) {
        lua_createtable(L, 0, 8);
        haylen::lua::Stack::push(L, value.os);
        lua_setfield(L, -2, "os");
        haylen::lua::Stack::push(L, value.osVersion);
        lua_setfield(L, -2, "osVersion");
        haylen::lua::Stack::push(L, value.deviceModel);
        lua_setfield(L, -2, "deviceModel");
        haylen::lua::Stack::push(L, value.manufacturer);
        lua_setfield(L, -2, "manufacturer");
        haylen::lua::Stack::push(L, value.deviceKind);
        lua_setfield(L, -2, "deviceKind");
        haylen::lua::Stack::push(L, value.cpuName);
        lua_setfield(L, -2, "cpuName");
        haylen::lua::Stack::push(L, value.cpuCores);
        lua_setfield(L, -2, "cpuCores");
        haylen::lua::Stack::push(L, value.memoryBytes);
        lua_setfield(L, -2, "memoryBytes");
    }
};

} // namespace haylen::lua::platform
