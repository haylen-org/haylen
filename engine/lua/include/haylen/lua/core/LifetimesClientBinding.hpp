// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `6b9247de9c712ee4f762e2ac11079edee1acc5eb0cf54cb2d8e602c6c79f223b`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/LifetimesClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::core {

// The client of the service `haylen.core.Lifetimes` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The owners of what plugins register, each one a lifetime of the kernel. When an owner ends, every registration, listener, sink, task and hold made under it ends and its callbacks are released once, on the frame thread. An owner of 0 belongs to nothing and never ends.
class LifetimesClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.core.Lifetimes";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 6> methods{{
            {"create", &create},
            {"end", &end},
            {"isEnded", &isEnded},
            {"addEndAction", &addEndAction},
            {"removeEndAction", &removeEndAction},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int create(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::LifetimesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto options = readCoreLifetimesOptions(L, 2);
            const auto result = client.create(options);
            haylen::lua::ContractValues::pushOwner(L, result);
            return 1;
        });
        // clang-format on
    }

    static int end(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::LifetimesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto target = haylen::lua::ContractValues::readOwner(L, 2);
            client.end(target);
            return 0;
        });
        // clang-format on
    }

    static int isEnded(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::LifetimesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto target = haylen::lua::ContractValues::readOwner(L, 2);
            const auto result = client.isEnded(target);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int addEndAction(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::LifetimesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto target = haylen::lua::ContractValues::readOwner(L, 2);
            const auto callback = haylen::lua::ContractValues::readCallback(L, 3, &pushCCoreLifetimesEnded);
            const auto result = client.addEndAction(target, callback);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int removeEndAction(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::LifetimesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto action = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.removeEndAction(action);
            return 0;
        });
        // clang-format on
    }

    static void pushCCoreLifetimesEnded(lua_State* L, const void* value) {
        pushCoreLifetimesEnded(L, haylen::core::LifetimesClient::Ended::fromC(*static_cast<const HaylenCoreLifetimesEnded*>(value)));
    }

    static void pushCoreLifetimesEnded(lua_State* L, const haylen::core::LifetimesClient::Ended& value) {
        lua_createtable(L, 0, 1);
        haylen::lua::ContractValues::pushOwner(L, value.target);
        lua_setfield(L, -2, "target");
    }

    [[nodiscard]] static haylen::core::LifetimesClient::Options readCoreLifetimesOptions(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::core::LifetimesClient::Options result;
        lua_getfield(L, table, "parent");
        if (!lua_isnil(L, -1)) {
            result.parent = haylen::lua::ContractValues::readOwner(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::core
