// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `043a57c7b086adaebc2c095199b6d67b9c27d91200717e7e82187a605d9bcce7`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/ContractStruct.hpp"
#include "haylen/core/ProcessMode.hpp"
#include "haylen/core/ProcessModeSourceClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/timers/TimersClient.hpp"

namespace haylen::lua::timers {

// The client of the service `haylen.timers.Timers` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The timers of one engine, which fire in the stage `haylen.stage.update` before the plugins and the scenes update.
class TimersClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.timers.Timers";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 9> methods{{
            {"after", &after},
            {"every", &every},
            {"cancel", &cancel},
            {"pause", &pause},
            {"resume", &resume},
            {"isActive", &isActive},
            {"isPaused", &isPaused},
            {"getCount", &getCount},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int after(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::timers::TimersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto seconds = haylen::lua::Stack::read<double>(L, 2);
            const auto fired = haylen::lua::ContractValues::readCallback(L, 3, &pushCTimersTimersFired, storage);
            const auto options = readTimersTimersOptions(L, 4);
            haylen::lua::ContractValues::handOver(L, 4, {"parent"}, "\"haylen.timers.Timers\", which took it in \"after\"");
            storage.handCallbacks();
            const auto result = client.after(seconds, fired, options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int every(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::timers::TimersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto seconds = haylen::lua::Stack::read<double>(L, 2);
            const auto fired = haylen::lua::ContractValues::readCallback(L, 3, &pushCTimersTimersFired, storage);
            const auto options = readTimersTimersOptions(L, 4);
            haylen::lua::ContractValues::handOver(L, 4, {"parent"}, "\"haylen.timers.Timers\", which took it in \"every\"");
            storage.handCallbacks();
            const auto result = client.every(seconds, fired, options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int cancel(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::timers::TimersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto timer = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.cancel(timer);
            return 0;
        });
        // clang-format on
    }

    static int pause(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::timers::TimersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto timer = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.pause(timer);
            return 0;
        });
        // clang-format on
    }

    static int resume(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::timers::TimersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto timer = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.resume(timer);
            return 0;
        });
        // clang-format on
    }

    static int isActive(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::timers::TimersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto timer = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.isActive(timer);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int isPaused(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::timers::TimersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto timer = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.isPaused(timer);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getCount(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::timers::TimersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getCount();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushCTimersTimersFired(lua_State* L, const void* value) {
        pushTimersTimersFired(L, haylen::core::ContractStruct::read<haylen::timers::TimersClient::Fired>(value));
    }

    static void pushTimersTimersFired(lua_State* L, const haylen::timers::TimersClient::Fired& value) {
        lua_createtable(L, 0, 1);
        haylen::lua::Stack::push(L, value.timer);
        lua_setfield(L, -2, "timer");
    }

    [[nodiscard]] static haylen::core::ProcessModeSourceClient readCoreProcessModeSourceObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.core.ProcessModeSource", object)) {
            return haylen::core::ProcessModeSourceClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.core.ProcessModeSource", "Scripts call the objects of the interface \"haylen.core.ProcessModeSource\" and implement none. Scripts give a timer or a tween the mode of its owner through the `owner` of its options, and the engine follows the `processMode` of that owner, so no script implements a source. Implement it in the engine part of the plugin.");
        return haylen::core::ProcessModeSourceClient();
    }

    [[nodiscard]] static haylen::timers::TimersClient::Options readTimersTimersOptions(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::timers::TimersClient::Options result;
        haylen::lua::ContractValues::readField(L, table, "processMode", [&] { result.processMode = haylen::lua::Stack::read<haylen::core::ProcessMode>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "parent", [&] { result.parent = readCoreProcessModeSourceObject(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "unscaled", [&] { result.unscaled = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "count", [&] { result.count = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "owner", [&] { result.owner = haylen::lua::ContractValues::readOwner(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::timers
