// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `77829487fc90e8339436e1edf6f2e405fbb4dd053d1de6fe4459bcdf477a50cc`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/scenes/SceneTypeClient.hpp"

namespace haylen::lua::scenes {

// The client of the interface `haylen.scenes.SceneType` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A type of scene that a plugin adds by name, whose hooks the engine calls for every scene of the type with the handle of the scene, through the states that every scene passes: it loads, enters, is covered while other scenes sit on top, exits and unloads.
class SceneTypeClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.scenes.SceneType";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 18> methods{{
            {"load", &load},
            {"enter", &enter},
            {"enterTransitionFinished", &enterTransitionFinished},
            {"exitTransitionStarted", &exitTransitionStarted},
            {"exit", &exit},
            {"unload", &unload},
            {"covered", &covered},
            {"uncovered", &uncovered},
            {"paused", &paused},
            {"unpaused", &unpaused},
            {"fixedUpdate", &fixedUpdate},
            {"update", &update},
            {"lateUpdate", &lateUpdate},
            {"render", &render},
            {"ui", &ui},
            {"isTransparent", &isTransparent},
            {"getProcessMode", &getProcessMode},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int load(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::SceneTypeClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto scene = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto parameters = haylen::lua::VariantConverter::read(L, 3);
            const auto result = client.load(scene, parameters);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int enter(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::SceneTypeClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto scene = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto parameters = haylen::lua::VariantConverter::read(L, 3);
            client.enter(scene, parameters);
            return 0;
        });
        // clang-format on
    }

    static int enterTransitionFinished(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::SceneTypeClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto scene = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.enterTransitionFinished(scene);
            return 0;
        });
        // clang-format on
    }

    static int exitTransitionStarted(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::SceneTypeClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto scene = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.exitTransitionStarted(scene);
            return 0;
        });
        // clang-format on
    }

    static int exit(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::SceneTypeClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto scene = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.exit(scene);
            return 0;
        });
        // clang-format on
    }

    static int unload(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::SceneTypeClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto scene = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.unload(scene);
            return 0;
        });
        // clang-format on
    }

    static int covered(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::SceneTypeClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto scene = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.covered(scene);
            return 0;
        });
        // clang-format on
    }

    static int uncovered(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::SceneTypeClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto scene = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.uncovered(scene);
            return 0;
        });
        // clang-format on
    }

    static int paused(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::SceneTypeClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto scene = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.paused(scene);
            return 0;
        });
        // clang-format on
    }

    static int unpaused(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::SceneTypeClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto scene = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.unpaused(scene);
            return 0;
        });
        // clang-format on
    }

    static int fixedUpdate(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::SceneTypeClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto scene = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto step = haylen::lua::Stack::read<float>(L, 3);
            client.fixedUpdate(scene, step);
            return 0;
        });
        // clang-format on
    }

    static int update(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::SceneTypeClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto scene = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto delta = haylen::lua::Stack::read<float>(L, 3);
            client.update(scene, delta);
            return 0;
        });
        // clang-format on
    }

    static int lateUpdate(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::SceneTypeClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto scene = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto delta = haylen::lua::Stack::read<float>(L, 3);
            client.lateUpdate(scene, delta);
            return 0;
        });
        // clang-format on
    }

    static int render(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::SceneTypeClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto scene = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.render(scene);
            return 0;
        });
        // clang-format on
    }

    static int ui(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::SceneTypeClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto scene = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.ui(scene);
            return 0;
        });
        // clang-format on
    }

    static int isTransparent(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::SceneTypeClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto scene = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.isTransparent(scene);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getProcessMode(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::SceneTypeClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto scene = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getProcessMode(scene);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::scenes
