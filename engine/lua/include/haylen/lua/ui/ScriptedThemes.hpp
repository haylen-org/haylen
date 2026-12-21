// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `2df060b23e24e11873b0130a6600fb5dc692389d2fa1372d8791e24e273f66fd`.
#pragma once

#include <lua.hpp>

#include <exception>
#include <string>
#include <string_view>

#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/ui/ThemesProvider.hpp"

namespace haylen::lua::ui {

// The provider of `haylen.ui.Themes` that the Lua part of a plugin gives through the table that its plugin file provides under the name of the service, calling the method of the table with the name of each function. The themes that the GUIs draw with, among which the app picks the theme on screen by name.
class ScriptedThemes final : public haylen::ui::ThemesProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedThemes() noexcept : ScriptedProvider(kService) {}

    static constexpr std::string_view kService = "haylen.ui.Themes";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    void setActive(std::string_view name, const haylen::ui::ThemesClient::Change& options) override {
        // clang-format off
        runMethod("setActive", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            pushThemesChange(L, options);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    [[nodiscard]] std::string_view getActive() noexcept override {
        try {
            // clang-format off
            runMethod("getActive", [&](lua_State* L) {
                callMethod(L, 0, 1);
                getActiveResult = haylen::lua::Stack::read<std::string>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return getActiveResult;
    }

    [[nodiscard]] bool isMoving() noexcept override {
        bool result{};
        try {
            // clang-format off
            runMethod("isMoving", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<bool>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

  private:
    static void pushThemesChange(lua_State* L, const haylen::ui::ThemesClient::Change& value) {
        lua_createtable(L, 0, 1);
        haylen::lua::Stack::push(L, value.seconds);
        lua_setfield(L, -2, "seconds");
    }

    std::string getActiveResult;
};

} // namespace haylen::lua::ui
