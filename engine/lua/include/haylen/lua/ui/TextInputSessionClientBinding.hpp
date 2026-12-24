// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `01bb112aecb2db0e1c52d46b739dcb374c7814b2914a3c1a2f5923f6048ce4d5`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/ui/TextInputSessionClient.hpp"

namespace haylen::lua::ui {

// The client of the interface `haylen.ui.TextInputSession` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A field of text that a plugin draws itself, such as a field of a layer of its own, which edits through the text input of the platform with its input methods and its on-screen keyboard while its session lasts.
class TextInputSessionClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.TextInputSession";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 6> methods{{
            {"edit", &edit},
            {"submit", &submit},
            {"end", &end},
            {"undo", &undo},
            {"redo", &redo},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int edit(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::TextInputSessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto text = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto selectionStart = haylen::lua::Stack::read<std::int32_t>(L, 3);
            const auto selectionEnd = haylen::lua::Stack::read<std::int32_t>(L, 4);
            client.edit(text, selectionStart, selectionEnd);
            return 0;
        });
        // clang-format on
    }

    static int submit(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::TextInputSessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.submit();
            return 0;
        });
        // clang-format on
    }

    static int end(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::TextInputSessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.end();
            return 0;
        });
        // clang-format on
    }

    static int undo(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::TextInputSessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.undo();
            return 0;
        });
        // clang-format on
    }

    static int redo(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::TextInputSessionClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.redo();
            return 0;
        });
        // clang-format on
    }
};

} // namespace haylen::lua::ui
