// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `a5751144e7ec7ca9bbf1535eb90875c7811ddf9f12191efb1768dfd2da61663b`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/input/GlyphSetClient.hpp"
#include "haylen/input/GlyphSetProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::input {

// The provider of the interface `haylen.input.GlyphSet` that a Lua table gives, calling the method of the table with the name of each function. A set of glyphs that a plugin implements, the pictures of the controls of the devices it knows, such as the buttons of the gamepads of a console or the keys of a keyboard in the art of an app, which prompts show for the bindings of the actions.
class ScriptedGlyphSetProvider final : public haylen::input::GlyphSetProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedGlyphSetProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.input.GlyphSet";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"find"});
    }

    [[nodiscard]] std::string_view find(const haylen::input::GlyphSetClient::Request& request) override {
        results.clear();
        std::string_view result{};
        // clang-format off
        runMethod("find", [&](lua_State* L) {
            pushInputGlyphSetRequest(L, request);
            callMethod(L, 1, 1);
            result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        });
        // clang-format on
        return result;
    }

  private:
    static void pushInputGlyphSetRequest(lua_State* L, const haylen::input::GlyphSetClient::Request& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.binding);
        lua_setfield(L, -2, "binding");
        haylen::lua::Stack::push(L, value.gamepad);
        lua_setfield(L, -2, "gamepad");
        haylen::lua::Stack::push(L, value.labels);
        lua_setfield(L, -2, "labels");
        haylen::lua::Stack::push(L, value.gamepadName);
        lua_setfield(L, -2, "gamepadName");
    }

    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::input
