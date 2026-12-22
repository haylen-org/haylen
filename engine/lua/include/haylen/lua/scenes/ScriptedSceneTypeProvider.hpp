// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `259b849891bd59e78b71203ca92d98e4e8db8d5574ba90af4fda22d817c27e65`.
#pragma once

#include <lua.hpp>
#include <string_view>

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

    void load(HaylenHandle scene, const haylen::core::Variant& parameters) override {
        // clang-format off
        runMethod("load", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            haylen::lua::VariantConverter::push(L, parameters);
            callMethod(L, 2, 0);
        });
        // clang-format on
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
};

} // namespace haylen::lua::scenes
