// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `71866c760062eaa26ea8fce980edd4c73e606cce8886a32e7019c8c61d14e58a`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/ui/ScreenClient.hpp"

namespace haylen::lua::ui {

// The client of the interface `haylen.ui.Screen` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A screen of a plugin that the navigation shows in a stack, a tab, a split or a presentation. The navigation builds its GUI from the tree that the screen returns the first time it shows, keeps that GUI while the screen lives and tells the screen each step of its life, after which `remove` ends it and the navigation calls it no more.
class ScreenClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.Screen";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 10> methods{{
            {"build", &build},
            {"appear", &appear},
            {"appeared", &appeared},
            {"disappear", &disappear},
            {"disappeared", &disappeared},
            {"update", &update},
            {"back", &back},
            {"remove", &remove},
            {"getName", &getName},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int build(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::ScreenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.build();
            haylen::lua::VariantConverter::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int appear(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::ScreenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.appear();
            return 0;
        });
        // clang-format on
    }

    static int appeared(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::ScreenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.appeared();
            return 0;
        });
        // clang-format on
    }

    static int disappear(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::ScreenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.disappear();
            return 0;
        });
        // clang-format on
    }

    static int disappeared(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::ScreenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.disappeared();
            return 0;
        });
        // clang-format on
    }

    static int update(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::ScreenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto deltaSeconds = haylen::lua::Stack::read<float>(L, 2);
            client.update(deltaSeconds);
            return 0;
        });
        // clang-format on
    }

    static int back(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::ScreenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.back();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::ScreenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.remove();
            return 0;
        });
        // clang-format on
    }

    static int getName(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::ScreenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getName();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::ui
