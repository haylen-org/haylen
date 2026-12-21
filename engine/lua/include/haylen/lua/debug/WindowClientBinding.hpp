// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `a457a5c4adb6c2290519a116d957b3043e0b30840696d713940ec7c5876170d3`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/debug/WindowClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::debug {

// The client of the interface `haylen.debug.Window` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A window of the debug tools, which shows in the debug layer of the UI, over every other layer, with the look of the debug theme, a title bar that moves it and closes it and a body that scrolls. The window gives the nodes of its body as the trees of `haylen.ui` and hears what they report.
class WindowClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.debug.Window";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 7> methods{{
            {"getTitle", &getTitle},
            {"isShown", &isShown},
            {"getRevision", &getRevision},
            {"getBody", &getBody},
            {"hear", &hear},
            {"close", &close},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getTitle(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getTitle();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int isShown(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.isShown();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getRevision(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getRevision();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getBody(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getBody();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int hear(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto node = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto event = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            client.hear(node, event);
            return 0;
        });
        // clang-format on
    }

    static int close(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::WindowClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.close();
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::debug
