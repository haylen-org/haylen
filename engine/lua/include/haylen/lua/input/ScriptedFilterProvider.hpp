// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `e379e086c7baeb4e29d447d7a24cb5ef19ea481286c2e5483b764b799786aa24`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/input/FilterClient.hpp"
#include "haylen/input/FilterProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/EventQueueClient.hpp"

namespace haylen::lua::input {

// The provider of the interface `haylen.input.Filter` that a Lua table gives, calling the method of the table with the name of each function. A filter that a plugin adds, which hears the input of the player as it arrives, before the input, the UI and the app read it, and takes what it handles itself.
class ScriptedFilterProvider final : public haylen::input::FilterProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedFilterProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.input.Filter";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"filter"});
    }

    [[nodiscard]] bool filter(const haylen::input::FilterClient::Input& input) override {
        bool result{};
        // clang-format off
        runMethod("filter", [&](lua_State* L) {
            pushInputFilterInput(L, input);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        return result;
    }

  private:
    static void pushInputFilterInput(lua_State* L, const haylen::input::FilterClient::Input& value) {
        lua_createtable(L, 0, 18);
        haylen::lua::Stack::push(L, value.type);
        lua_setfield(L, -2, "type");
        haylen::lua::Stack::push(L, value.key);
        lua_setfield(L, -2, "key");
        haylen::lua::Stack::push(L, value.repeat);
        lua_setfield(L, -2, "repeat");
        haylen::lua::Stack::push(L, value.shift);
        lua_setfield(L, -2, "shift");
        haylen::lua::Stack::push(L, value.control);
        lua_setfield(L, -2, "control");
        haylen::lua::Stack::push(L, value.alt);
        lua_setfield(L, -2, "alt");
        haylen::lua::Stack::push(L, value.super);
        lua_setfield(L, -2, "super");
        haylen::lua::Stack::push(L, value.character);
        lua_setfield(L, -2, "character");
        haylen::lua::Stack::push(L, value.button);
        lua_setfield(L, -2, "button");
        haylen::lua::Stack::push(L, value.position);
        lua_setfield(L, -2, "position");
        haylen::lua::Stack::push(L, value.delta);
        lua_setfield(L, -2, "delta");
        haylen::lua::Stack::push(L, value.scroll);
        lua_setfield(L, -2, "scroll");
        haylen::lua::Stack::push(L, value.precise);
        lua_setfield(L, -2, "precise");
        haylen::lua::Stack::push(L, value.rotation);
        lua_setfield(L, -2, "rotation");
        haylen::lua::Stack::push(L, value.touch);
        lua_setfield(L, -2, "touch");
        haylen::lua::Stack::push(L, value.display);
        lua_setfield(L, -2, "display");
        haylen::lua::Stack::push(L, value.fromPen);
        lua_setfield(L, -2, "fromPen");
        pushPlatformEventQueuePen(L, value.pen);
        lua_setfield(L, -2, "pen");
    }

    static void pushPlatformEventQueuePen(lua_State* L, const haylen::platform::EventQueueClient::Pen& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.pressure);
        lua_setfield(L, -2, "pressure");
        haylen::lua::Stack::push(L, value.tilt);
        lua_setfield(L, -2, "tilt");
        haylen::lua::Stack::push(L, value.rotation);
        lua_setfield(L, -2, "rotation");
    }
};

} // namespace haylen::lua::input
