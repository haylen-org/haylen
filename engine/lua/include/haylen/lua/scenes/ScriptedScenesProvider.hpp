// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `6d72ed8ed1ed58c27d83c5419ed00cc28be20ec46ab7d39c20edb48e748d5064`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/scenes/Outcome.hpp"
#include "haylen/scenes/SceneClient.hpp"
#include "haylen/scenes/ScenesClient.hpp"
#include "haylen/scenes/ScenesProvider.hpp"
#include "haylen/scenes/State.hpp"
#include "haylen/scenes/TransitionClient.hpp"

namespace haylen::lua::scenes {

// The provider of the service `haylen.scenes.Scenes` that a Lua table gives, calling the method of the table with the name of each function. The stack of scenes of one engine. A change starts at the next update and plays its transition on real time, so it runs while the game is paused, and changes that the app asks for during a change wait for it in order.
class ScriptedScenesProvider final : public haylen::scenes::ScenesProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedScenesProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.scenes.Scenes";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"push", "replace", "completeLoad", "failLoad", "setLoadProgress", "pop", "getOwner", "getTree", "getDepth", "isTransitioning", "pushScene", "replaceScene", "makeScene", "lendScene", "describe", "popTo", "preload", "cancelPreload", "isPreloaded", "clear", "getScene", "getLoadingViewOpacity", "makeEffect"});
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

    void completeLoad(HaylenHandle scene) override {
        // clang-format off
        runMethod("completeLoad", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void failLoad(HaylenHandle scene, std::string_view message) override {
        // clang-format off
        runMethod("failLoad", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            haylen::lua::Stack::push(L, message);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void setLoadProgress(HaylenHandle scene, float value, std::string_view message) override {
        // clang-format off
        runMethod("setLoadProgress", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            haylen::lua::Stack::push(L, value);
            haylen::lua::Stack::push(L, message);
            callMethod(L, 3, 0);
        });
        // clang-format on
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

    [[nodiscard]] std::uint64_t getTree(HaylenHandle scene, std::uint32_t dimension) override {
        std::uint64_t result{};
        // clang-format off
        runMethod("getTree", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            haylen::lua::Stack::push(L, dimension);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<std::uint64_t>(L, -1);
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

    void pushScene(haylen::scenes::SceneClient scene, const haylen::scenes::ScenesClient::Change& options) override {
        // clang-format off
        runMethod("pushScene", [&](lua_State* L) {
            haylen::lua::ContractValues::pushObject(L, scene.getObject(), "haylen.scenes.Scene");
            pushScenesScenesChange(L, options);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void replaceScene(haylen::scenes::SceneClient scene, const haylen::scenes::ScenesClient::Change& options) override {
        // clang-format off
        runMethod("replaceScene", [&](lua_State* L) {
            haylen::lua::ContractValues::pushObject(L, scene.getObject(), "haylen.scenes.Scene");
            pushScenesScenesChange(L, options);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::scenes::SceneClient makeScene(std::string_view type) override {
        haylen::scenes::SceneClient result{};
        // clang-format off
        runMethod("makeScene", [&](lua_State* L) {
            haylen::lua::Stack::push(L, type);
            callMethod(L, 1, 1);
            result = readScenesSceneObject(L, -1);
            haylen::lua::ContractValues::handOver(L, -1, {}, "the caller of \"makeScene\" of \"haylen.scenes.Scenes\", which the function returned it to");
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::scenes::SceneClient lendScene(HaylenHandle scene) override {
        haylen::scenes::SceneClient result{};
        // clang-format off
        runMethod("lendScene", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            callMethod(L, 1, 1);
            result = readScenesSceneObject(L, -1);
            haylen::lua::ContractValues::handOver(L, -1, {}, "the caller of \"lendScene\" of \"haylen.scenes.Scenes\", which the function returned it to");
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::scenes::ScenesClient::Description describe(haylen::scenes::SceneClient scene) override {
        results.clear();
        haylen::lua::ContractValues::Lent lent;
        haylen::scenes::ScenesClient::Description result{};
        // clang-format off
        runMethod("describe", [&](lua_State* L) {
            haylen::lua::ContractValues::pushObject(L, scene.getObject(), "haylen.scenes.Scene", &lent);
            callMethod(L, 1, 1);
            result = readScenesScenesDescription(L, -1, results);
        });
        // clang-format on
        return result;
    }

    void popTo(std::uint32_t level, const haylen::scenes::ScenesClient::Change& options) override {
        // clang-format off
        runMethod("popTo", [&](lua_State* L) {
            haylen::lua::Stack::push(L, level);
            pushScenesScenesChange(L, options);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void preload(haylen::scenes::SceneClient scene, const haylen::scenes::ScenesClient::Change& options) override {
        // clang-format off
        runMethod("preload", [&](lua_State* L) {
            haylen::lua::ContractValues::pushObject(L, scene.getObject(), "haylen.scenes.Scene");
            pushScenesScenesChange(L, options);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void cancelPreload(haylen::scenes::SceneClient scene) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        runMethod("cancelPreload", [&](lua_State* L) {
            haylen::lua::ContractValues::pushObject(L, scene.getObject(), "haylen.scenes.Scene", &lent);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] bool isPreloaded(haylen::scenes::SceneClient scene) override {
        haylen::lua::ContractValues::Lent lent;
        bool result{};
        // clang-format off
        runMethod("isPreloaded", [&](lua_State* L) {
            haylen::lua::ContractValues::pushObject(L, scene.getObject(), "haylen.scenes.Scene", &lent);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        return result;
    }

    void clear() override {
        // clang-format off
        runMethod("clear", [&](lua_State* L) {
            callMethod(L, 0, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::scenes::SceneClient getScene(std::uint32_t index) override {
        haylen::scenes::SceneClient result{};
        // clang-format off
        runMethod("getScene", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            callMethod(L, 1, 1);
            result = lua_isnoneornil(L, -1) ? haylen::scenes::SceneClient() : readScenesSceneObject(L, -1);
            haylen::lua::ContractValues::handOver(L, -1, {}, "the caller of \"getScene\" of \"haylen.scenes.Scenes\", which the function returned it to");
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] float getLoadingViewOpacity() noexcept override {
        float result{};
        try {
            // clang-format off
            runMethod("getLoadingViewOpacity", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<float>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] haylen::scenes::TransitionClient makeEffect(std::string_view name, const haylen::scenes::ScenesClient::EffectOptions& options) override {
        haylen::scenes::TransitionClient result{};
        // clang-format off
        runMethod("makeEffect", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            pushScenesScenesEffectOptions(L, options);
            callMethod(L, 2, 1);
            result = lua_isnoneornil(L, -1) ? haylen::scenes::TransitionClient() : readScenesTransitionObject(L, -1);
            haylen::lua::ContractValues::handOver(L, -1, {}, "the caller of \"makeEffect\" of \"haylen.scenes.Scenes\", which the function returned it to");
        });
        // clang-format on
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
        lua_createtable(L, 0, 9);
        haylen::lua::VariantConverter::push(L, value.parameters);
        lua_setfield(L, -2, "parameters");
        haylen::lua::Stack::push(L, value.transition);
        lua_setfield(L, -2, "transition");
        haylen::lua::Stack::push(L, value.seconds);
        lua_setfield(L, -2, "seconds");
        haylen::lua::Stack::push(L, value.easing);
        lua_setfield(L, -2, "easing");
        haylen::lua::ContractValues::pushObject(L, value.custom.getObject(), "haylen.scenes.Transition");
        lua_setfield(L, -2, "custom");
        haylen::lua::Stack::push(L, value.inputDuringChange);
        lua_setfield(L, -2, "inputDuringChange");
        haylen::lua::Stack::push(L, value.motionReduction);
        lua_setfield(L, -2, "motionReduction");
        haylen::lua::ContractValues::pushOwner(L, value.owner);
        lua_setfield(L, -2, "owner");
        haylen::lua::ContractValues::pushCallback(L, value.ended, &callScenesScenesEnded);
        lua_setfield(L, -2, "ended");
    }

    static void pushScenesScenesEffectOptions(lua_State* L, const haylen::scenes::ScenesClient::EffectOptions& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.direction);
        lua_setfield(L, -2, "direction");
        haylen::lua::Stack::push(L, value.color);
        lua_setfield(L, -2, "color");
    }

    [[nodiscard]] static haylen::scenes::SceneClient readScenesSceneObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.scenes.Scene", object)) {
            return haylen::scenes::SceneClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.scenes.Scene", "Scripts call the objects of the interface \"haylen.scenes.Scene\" and implement none. Scripts hand the tables of their scenes to `haylen.scene`, which lends them to the service, so no script implements one. Implement it in the engine part of the plugin.");
        return haylen::scenes::SceneClient();
    }

    [[nodiscard]] static haylen::scenes::ScenesClient::Description readScenesScenesDescription(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::scenes::ScenesClient::Description result;
        haylen::lua::ContractValues::readField(L, table, "scene", [&] { result.scene = haylen::lua::Stack::read<HaylenHandle>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "state", [&] { result.state = haylen::lua::Stack::read<haylen::scenes::State>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "progress", [&] { result.progress = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "takingInput", [&] { result.takingInput = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::scenes::ScenesClient::Ended readScenesScenesEnded(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::scenes::ScenesClient::Ended result;
        haylen::lua::ContractValues::readField(L, table, "outcome", [&] { result.outcome = haylen::lua::Stack::read<haylen::scenes::Outcome>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "message", [&] { result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::scenes::TransitionClient readScenesTransitionObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.scenes.Transition", object)) {
            return haylen::scenes::TransitionClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.scenes.Transition", "Scripts call the objects of the interface \"haylen.scenes.Transition\" and implement none. Scripts describe their transitions in the options of `haylen.scene`, which lends them to the service, so no script implements one. Implement it in the engine part of the plugin.");
        return haylen::scenes::TransitionClient();
    }

    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::scenes
