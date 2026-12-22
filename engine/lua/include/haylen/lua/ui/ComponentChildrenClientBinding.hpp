// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `cb8423c84cbbcb30ffc831d26016215aed2fb5625dff2802b48a4b0eec700137`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/ui/ComponentChildrenClient.hpp"

namespace haylen::lua::ui {

// The client of the interface `haylen.ui.ComponentChildren` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The children of a node of a kind of a plugin, which the UI hands the kind while it measures and arranges the node, in the order of the tree.
class ComponentChildrenClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.ComponentChildren";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"getCount", &getCount},
            {"measure", &measure},
            {"place", &place},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getCount(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::ComponentChildrenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getCount();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int measure(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::ComponentChildrenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto index = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto available = haylen::lua::Stack::read<haylen::math::Vec2>(L, 3);
            const auto result = client.measure(index, available);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int place(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::ComponentChildrenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto index = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto bounds = haylen::lua::Stack::read<haylen::math::Rect2D>(L, 3);
            client.place(index, bounds);
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::ui
