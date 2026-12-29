// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `678d13d6a86a8dcbee4751ea6ae8c7ce348686d5c8396134d554797037167b61`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/timers/TimersClient.hpp"
#include "haylen/timers/TimersProvider.hpp"

namespace haylen::lua::timers {

// The provider of the service `haylen.timers.Timers` that a Lua table gives, calling the method of the table with the name of each function. The timers of one engine, which fire in the stage `haylen.stage.update` before the plugins and the scenes update.
class ScriptedTimersProvider final : public haylen::timers::TimersProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedTimersProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.timers.Timers";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"after", "every", "cancel", "pause", "resume", "isActive", "isPaused", "getCount"});
    }

    [[nodiscard]] HaylenHandle after(double seconds, HaylenCallback fired, const haylen::timers::TimersClient::Options& options) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("after", [&](lua_State* L) {
            haylen::lua::Stack::push(L, seconds);
            haylen::lua::ContractValues::pushCallback(L, fired, &callTimersTimersFired);
            pushTimersTimersOptions(L, options);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] HaylenHandle every(double seconds, HaylenCallback fired, const haylen::timers::TimersClient::Options& options) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("every", [&](lua_State* L) {
            haylen::lua::Stack::push(L, seconds);
            haylen::lua::ContractValues::pushCallback(L, fired, &callTimersTimersFired);
            pushTimersTimersOptions(L, options);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void cancel(HaylenHandle timer) override {
        // clang-format off
        runMethod("cancel", [&](lua_State* L) {
            haylen::lua::Stack::push(L, timer);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void pause(HaylenHandle timer) override {
        // clang-format off
        runMethod("pause", [&](lua_State* L) {
            haylen::lua::Stack::push(L, timer);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void resume(HaylenHandle timer) override {
        // clang-format off
        runMethod("resume", [&](lua_State* L) {
            haylen::lua::Stack::push(L, timer);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] bool isActive(HaylenHandle timer) noexcept override {
        bool result{};
        try {
            // clang-format off
            runMethod("isActive", [&](lua_State* L) {
                haylen::lua::Stack::push(L, timer);
                callMethod(L, 1, 1);
                result = haylen::lua::Stack::read<bool>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] bool isPaused(HaylenHandle timer) noexcept override {
        bool result{};
        try {
            // clang-format off
            runMethod("isPaused", [&](lua_State* L) {
                haylen::lua::Stack::push(L, timer);
                callMethod(L, 1, 1);
                result = haylen::lua::Stack::read<bool>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] std::uint32_t getCount() noexcept override {
        std::uint32_t result{};
        try {
            // clang-format off
            runMethod("getCount", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<std::uint32_t>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

  private:
    static void callTimersTimersFired(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        const haylen::timers::TimersClient::Fired value = readTimersTimersFired(L, index);
        const HaylenTimersTimersFired converted = haylen::timers::TimersClient::Fired::toC(value);
        callback.invoke(converted.header);
    }

    static void pushTimersTimersOptions(lua_State* L, const haylen::timers::TimersClient::Options& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.processMode);
        lua_setfield(L, -2, "processMode");
        haylen::lua::ContractValues::pushObject(L, value.parent.getObject(), "haylen.core.ProcessModeSource");
        lua_setfield(L, -2, "parent");
        haylen::lua::Stack::push(L, value.unscaled);
        lua_setfield(L, -2, "unscaled");
        haylen::lua::Stack::push(L, value.count);
        lua_setfield(L, -2, "count");
        haylen::lua::ContractValues::pushOwner(L, value.owner);
        lua_setfield(L, -2, "owner");
    }

    [[nodiscard]] static haylen::timers::TimersClient::Fired readTimersTimersFired(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::timers::TimersClient::Fired result;
        haylen::lua::ContractValues::readField(L, table, "timer", [&] { result.timer = haylen::lua::Stack::read<HaylenHandle>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::timers
