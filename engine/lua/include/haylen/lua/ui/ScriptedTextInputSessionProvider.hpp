// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `5f6335b9de3dee0ded7a5751bd05bd10198eacec4698ec26a0681e6f075c3197`.
#pragma once

#include <lua.hpp>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/ui/TextInputSessionProvider.hpp"

namespace haylen::lua::ui {

// The provider of the interface `haylen.ui.TextInputSession` that a Lua table gives, calling the method of the table with the name of each function. A field of text that a plugin draws itself, such as a field of a layer of its own, which edits through the text input of the platform with its input methods and its on-screen keyboard while its session lasts.
class ScriptedTextInputSessionProvider final : public haylen::ui::TextInputSessionProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedTextInputSessionProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.TextInputSession";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    void edit(std::string_view text, std::int32_t selectionStart, std::int32_t selectionEnd) override {
        // clang-format off
        runMethod("edit", [&](lua_State* L) {
            haylen::lua::Stack::push(L, text);
            haylen::lua::Stack::push(L, selectionStart);
            haylen::lua::Stack::push(L, selectionEnd);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    void submit() override {
        // clang-format off
        runMethod("submit", [&](lua_State* L) {
            callMethod(L, 0, 0);
        });
        // clang-format on
    }

    void end() override {
        // clang-format off
        runMethod("end", [&](lua_State* L) {
            callMethod(L, 0, 0);
        });
        // clang-format on
    }

    void undo() override {
        // clang-format off
        runMethod("undo", [&](lua_State* L) {
            callMethod(L, 0, 0);
        });
        // clang-format on
    }

    void redo() override {
        // clang-format off
        runMethod("redo", [&](lua_State* L) {
            callMethod(L, 0, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::ui
