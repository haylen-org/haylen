// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `47a7fac3bdd59d8a37b48f05818ecd4754ee72907fe8de5584425348711e615f`.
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

    // What the table at the index needs of the functions that belong together and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] static std::string_view findMissing(lua_State* L, int index) {
        if (!hasMethod(L, index, "render") && !hasMethod(L, index, "ui") && !hasMethod(L, index, "update") && !hasMethod(L, index, "enter")) {
            return "one of the functions \"render\", \"ui\", \"update\" and \"enter\"";
        }
        return {};
    }

    [[nodiscard]] bool load(HaylenHandle scene, const haylen::core::Variant& parameters) override {
        bool result{};
        // clang-format off
        const bool given = tryMethod("load", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            haylen::lua::VariantConverter::push(L, parameters);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        if (!given) {
            return haylen::scenes::SceneTypeProvider::load(scene, parameters);
        }
        return result;
    }

    void enter(HaylenHandle scene, const haylen::core::Variant& parameters) override {
        // clang-format off
        const bool given = tryMethod("enter", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            haylen::lua::VariantConverter::push(L, parameters);
            callMethod(L, 2, 0);
        });
        // clang-format on
        if (!given) {
            haylen::scenes::SceneTypeProvider::enter(scene, parameters);
        }
    }

    void enterTransitionFinished(HaylenHandle scene) override {
        // clang-format off
        const bool given = tryMethod("enterTransitionFinished", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            callMethod(L, 1, 0);
        });
        // clang-format on
        if (!given) {
            haylen::scenes::SceneTypeProvider::enterTransitionFinished(scene);
        }
    }

    void exitTransitionStarted(HaylenHandle scene) override {
        // clang-format off
        const bool given = tryMethod("exitTransitionStarted", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            callMethod(L, 1, 0);
        });
        // clang-format on
        if (!given) {
            haylen::scenes::SceneTypeProvider::exitTransitionStarted(scene);
        }
    }

    void exit(HaylenHandle scene) override {
        // clang-format off
        const bool given = tryMethod("exit", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            callMethod(L, 1, 0);
        });
        // clang-format on
        if (!given) {
            haylen::scenes::SceneTypeProvider::exit(scene);
        }
    }

    void unload(HaylenHandle scene) override {
        // clang-format off
        const bool given = tryMethod("unload", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            callMethod(L, 1, 0);
        });
        // clang-format on
        if (!given) {
            haylen::scenes::SceneTypeProvider::unload(scene);
        }
    }

    void pause(HaylenHandle scene) override {
        // clang-format off
        const bool given = tryMethod("pause", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            callMethod(L, 1, 0);
        });
        // clang-format on
        if (!given) {
            haylen::scenes::SceneTypeProvider::pause(scene);
        }
    }

    void resume(HaylenHandle scene) override {
        // clang-format off
        const bool given = tryMethod("resume", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            callMethod(L, 1, 0);
        });
        // clang-format on
        if (!given) {
            haylen::scenes::SceneTypeProvider::resume(scene);
        }
    }

    void paused(HaylenHandle scene) override {
        // clang-format off
        const bool given = tryMethod("paused", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            callMethod(L, 1, 0);
        });
        // clang-format on
        if (!given) {
            haylen::scenes::SceneTypeProvider::paused(scene);
        }
    }

    void unpaused(HaylenHandle scene) override {
        // clang-format off
        const bool given = tryMethod("unpaused", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            callMethod(L, 1, 0);
        });
        // clang-format on
        if (!given) {
            haylen::scenes::SceneTypeProvider::unpaused(scene);
        }
    }

    void fixedUpdate(HaylenHandle scene, float step) override {
        // clang-format off
        const bool given = tryMethod("fixedUpdate", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            haylen::lua::Stack::push(L, step);
            callMethod(L, 2, 0);
        });
        // clang-format on
        if (!given) {
            haylen::scenes::SceneTypeProvider::fixedUpdate(scene, step);
        }
    }

    void update(HaylenHandle scene, float delta) override {
        // clang-format off
        const bool given = tryMethod("update", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            haylen::lua::Stack::push(L, delta);
            callMethod(L, 2, 0);
        });
        // clang-format on
        if (!given) {
            haylen::scenes::SceneTypeProvider::update(scene, delta);
        }
    }

    void lateUpdate(HaylenHandle scene, float delta) override {
        // clang-format off
        const bool given = tryMethod("lateUpdate", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            haylen::lua::Stack::push(L, delta);
            callMethod(L, 2, 0);
        });
        // clang-format on
        if (!given) {
            haylen::scenes::SceneTypeProvider::lateUpdate(scene, delta);
        }
    }

    void render(HaylenHandle scene) override {
        // clang-format off
        const bool given = tryMethod("render", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            callMethod(L, 1, 0);
        });
        // clang-format on
        if (!given) {
            haylen::scenes::SceneTypeProvider::render(scene);
        }
    }

    void ui(HaylenHandle scene) override {
        // clang-format off
        const bool given = tryMethod("ui", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            callMethod(L, 1, 0);
        });
        // clang-format on
        if (!given) {
            haylen::scenes::SceneTypeProvider::ui(scene);
        }
    }

    [[nodiscard]] bool isTransparent(HaylenHandle scene) override {
        bool result{};
        // clang-format off
        const bool given = tryMethod("isTransparent", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        if (!given) {
            return haylen::scenes::SceneTypeProvider::isTransparent(scene);
        }
        return result;
    }

    [[nodiscard]] haylen::core::ProcessMode getProcessMode(HaylenHandle scene) override {
        haylen::core::ProcessMode result{};
        // clang-format off
        const bool given = tryMethod("getProcessMode", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scene);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<haylen::core::ProcessMode>(L, -1);
        });
        // clang-format on
        if (!given) {
            return haylen::scenes::SceneTypeProvider::getProcessMode(scene);
        }
        return result;
    }
};

} // namespace haylen::lua::scenes
