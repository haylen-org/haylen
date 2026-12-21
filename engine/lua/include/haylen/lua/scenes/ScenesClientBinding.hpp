// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `49c661c258be82cfe8fba9d59c6563d90f8bdde3ae311975a009b9853dff24f8`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/scenes/ScenesClient.hpp"

namespace haylen::lua::scenes {

// The client of the service `haylen.scenes.Scenes` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The stack of scenes of one engine. A change starts at the next update and plays its transition on real time, so it runs while the game is paused, and changes that the app asks for during a change wait for it in order.
class ScenesClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.scenes.Scenes";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 7> methods{{
            {"push", &push},
            {"replace", &replace},
            {"pop", &pop},
            {"getOwner", &getOwner},
            {"getDepth", &getDepth},
            {"isTransitioning", &isTransitioning},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int push(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::ScenesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto type = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto options = readScenesScenesChange(L, 3, storage);
            const auto result = client.push(type, options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int replace(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::ScenesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto type = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto options = readScenesScenesChange(L, 3, storage);
            const auto result = client.replace(type, options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int pop(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::ScenesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto options = readScenesScenesChange(L, 2, storage);
            client.pop(options);
            return 0;
        });
        // clang-format on
    }

    static int getOwner(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::ScenesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto scene = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.getOwner(scene);
            haylen::lua::ContractValues::pushOwner(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getDepth(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::ScenesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getDepth();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int isTransitioning(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::ScenesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.isTransitioning();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushCScenesScenesEnded(lua_State* L, const void* value) {
        pushScenesScenesEnded(L, haylen::scenes::ScenesClient::Ended::fromC(*static_cast<const HaylenScenesScenesEnded*>(value)));
    }

    static void pushScenesScenesEnded(lua_State* L, const haylen::scenes::ScenesClient::Ended& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.outcome);
        lua_setfield(L, -2, "outcome");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    [[nodiscard]] static haylen::scenes::ScenesClient::Change readScenesScenesChange(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::scenes::ScenesClient::Change result;
        lua_getfield(L, table, "parameters");
        if (!lua_isnil(L, -1)) {
            result.parameters = haylen::lua::VariantConverter::read(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "transition");
        if (!lua_isnil(L, -1)) {
            result.transition = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "seconds");
        if (!lua_isnil(L, -1)) {
            result.seconds = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "easing");
        if (!lua_isnil(L, -1)) {
            result.easing = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "owner");
        if (!lua_isnil(L, -1)) {
            result.owner = haylen::lua::ContractValues::readOwner(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "ended");
        if (!lua_isnil(L, -1)) {
            result.ended = haylen::lua::ContractValues::readCallback(L, -1, &pushCScenesScenesEnded);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::scenes
