// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `55e2a295aae9db7e7b5307b54aa42c69997d339cccb7bc2dcfa955a79878989c`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/ui/GuisClient.hpp"
#include "haylen/ui/Placement.hpp"

namespace haylen::lua::ui {

// The client of the service `haylen.ui.Guis` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The GUIs of the app, each a tree of nodes that the UI lays out, draws and hands the input of the player.
class GuisClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.Guis";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 6> methods{{
            {"mount", &mount},
            {"unmount", &unmount},
            {"set", &set},
            {"getBounds", &getBounds},
            {"getCount", &getCount},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int mount(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::GuisClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto tree = haylen::lua::VariantConverter::read(L, 2);
            const auto options = readUiGuisMount(L, 3);
            const auto result = client.mount(tree, options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int unmount(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::GuisClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto gui = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.unmount(gui);
            return 0;
        });
        // clang-format on
    }

    static int set(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::GuisClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto gui = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto node = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto properties = haylen::lua::VariantConverter::read(L, 4);
            client.set(gui, node, properties);
            return 0;
        });
        // clang-format on
    }

    static int getBounds(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::GuisClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto gui = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto node = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto result = client.getBounds(gui, node);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getCount(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::GuisClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getCount();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::ui::GuisClient::Mount readUiGuisMount(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::GuisClient::Mount result;
        lua_getfield(L, table, "placement");
        if (!lua_isnil(L, -1)) {
            result.placement = haylen::lua::Stack::read<haylen::ui::Placement>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "layer");
        if (!lua_isnil(L, -1)) {
            result.layer = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "owner");
        if (!lua_isnil(L, -1)) {
            result.owner = haylen::lua::ContractValues::readOwner(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::ui
