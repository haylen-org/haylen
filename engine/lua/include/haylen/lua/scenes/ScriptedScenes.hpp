// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `8e02d06ef08a0f542e80f1eda49a411df51d36f79e0fa39cf82450067d07a547`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string_view>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/scenes/Outcome.hpp"
#include "haylen/scenes/ScenesClient.hpp"
#include "haylen/scenes/ScenesProvider.hpp"

namespace haylen::lua::scenes {

// The provider of the service `haylen.scenes.Scenes` that a Lua table gives, calling the method of the table with the name of each function. The stack of scenes of one engine. A change starts at the next update and plays its transition on real time, so it runs while the game is paused, and changes that the app asks for during a change wait for it in order.
class ScriptedScenes final : public haylen::scenes::ScenesProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedScenes() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.scenes.Scenes";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenHandle push(std::string_view type, const haylen::scenes::ScenesClient::Change& options) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("push", [&](lua_State* L) {
            haylen::lua::Stack::push(L, type);
            pushScenesScenesChange(L, options);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] HaylenHandle replace(std::string_view type, const haylen::scenes::ScenesClient::Change& options) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("replace", [&](lua_State* L) {
            haylen::lua::Stack::push(L, type);
            pushScenesScenesChange(L, options);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void pop(const haylen::scenes::ScenesClient::Change& options) override {
        // clang-format off
        runMethod("pop", [&](lua_State* L) {
            pushScenesScenesChange(L, options);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] HaylenOwner getOwner(HaylenHandle scene) override {
        HaylenOwner result{};
        // clang-format off
        runMethod("getOwner", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            callMethod(L, 1, 1);
            result = haylen::lua::ContractValues::readOwner(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] std::uint32_t getDepth() noexcept override {
        std::uint32_t result{};
        try {
            // clang-format off
            runMethod("getDepth", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<std::uint32_t>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] bool isTransitioning() noexcept override {
        bool result{};
        try {
            // clang-format off
            runMethod("isTransitioning", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<bool>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

  private:
    static void callScenesScenesEnded(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::scenes::ScenesClient::Ended value = readScenesScenesEnded(L, index, storage);
        const HaylenScenesScenesEnded converted = haylen::scenes::ScenesClient::Ended::toC(value);
        callback.invoke(converted.header);
    }

    static void pushScenesScenesChange(lua_State* L, const haylen::scenes::ScenesClient::Change& value) {
        lua_createtable(L, 0, 6);
        haylen::lua::VariantConverter::push(L, value.parameters);
        lua_setfield(L, -2, "parameters");
        haylen::lua::Stack::push(L, value.transition);
        lua_setfield(L, -2, "transition");
        haylen::lua::Stack::push(L, value.seconds);
        lua_setfield(L, -2, "seconds");
        haylen::lua::Stack::push(L, value.easing);
        lua_setfield(L, -2, "easing");
        haylen::lua::ContractValues::pushOwner(L, value.owner);
        lua_setfield(L, -2, "owner");
        haylen::lua::ContractValues::pushCallback(L, value.ended, &callScenesScenesEnded);
        lua_setfield(L, -2, "ended");
    }

    [[nodiscard]] static haylen::scenes::ScenesClient::Ended readScenesScenesEnded(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::scenes::ScenesClient::Ended result;
        lua_getfield(L, table, "outcome");
        if (!lua_isnil(L, -1)) {
            result.outcome = haylen::lua::Stack::read<haylen::scenes::Outcome>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "message");
        if (!lua_isnil(L, -1)) {
            result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::scenes
