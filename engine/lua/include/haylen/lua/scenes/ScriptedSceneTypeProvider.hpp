// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `fd305c7d967641047c706f3b022e5ed9b5d8f20d8b59f96e4e26042f7ed34b71`.
#pragma once

#include <lua.hpp>
#include <string_view>

#include "haylen/core/ProcessMode.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/scenes/SceneTypeProvider.hpp"

namespace haylen::lua::scenes {

// The provider of the interface `haylen.scenes.SceneType` that a Lua table gives, calling the method of the table with the name of each function. A type of scene that a plugin adds by name, whose hooks the engine calls for every scene of the type with the handle of the scene, through the states that every scene passes: it loads, enters, is covered while other scenes sit on top, exits and unloads.
class ScriptedSceneTypeProvider final : public haylen::scenes::SceneTypeProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedSceneTypeProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.scenes.SceneType";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] bool load(HaylenHandle scene, const haylen::core::Variant& parameters) override {
        bool result{};
        // clang-format off
        runMethod("load", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            haylen::lua::VariantConverter::push(L, parameters);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        return result;
    }

    void enter(HaylenHandle scene, const haylen::core::Variant& parameters) override {
        // clang-format off
        runMethod("enter", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            haylen::lua::VariantConverter::push(L, parameters);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void enterTransitionFinished(HaylenHandle scene) override {
        // clang-format off
        runMethod("enterTransitionFinished", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void exitTransitionStarted(HaylenHandle scene) override {
        // clang-format off
        runMethod("exitTransitionStarted", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void exit(HaylenHandle scene) override {
        // clang-format off
        runMethod("exit", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void unload(HaylenHandle scene) override {
        // clang-format off
        runMethod("unload", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void pause(HaylenHandle scene) override {
        // clang-format off
        runMethod("pause", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void resume(HaylenHandle scene) override {
        // clang-format off
        runMethod("resume", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void paused(HaylenHandle scene) override {
        // clang-format off
        runMethod("paused", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void unpaused(HaylenHandle scene) override {
        // clang-format off
        runMethod("unpaused", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void fixedUpdate(HaylenHandle scene, float step) override {
        // clang-format off
        runMethod("fixedUpdate", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            haylen::lua::Stack::push(L, step);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void update(HaylenHandle scene, float delta) override {
        // clang-format off
        runMethod("update", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            haylen::lua::Stack::push(L, delta);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void lateUpdate(HaylenHandle scene, float delta) override {
        // clang-format off
        runMethod("lateUpdate", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            haylen::lua::Stack::push(L, delta);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void render(HaylenHandle scene) override {
        // clang-format off
        runMethod("render", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void ui(HaylenHandle scene) override {
        // clang-format off
        runMethod("ui", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] bool isTransparent(HaylenHandle scene) override {
        bool result{};
        // clang-format off
        runMethod("isTransparent", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::core::ProcessMode getProcessMode(HaylenHandle scene) override {
        haylen::core::ProcessMode result{};
        // clang-format off
        runMethod("getProcessMode", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<haylen::core::ProcessMode>(L, -1);
        });
        // clang-format on
        return result;
    }
};

} // namespace haylen::lua::scenes
