// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `c3465259492802e8d28e11f84a0b8cc8b0170c255a9b87af62bb9adca16c240c`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/ui/ThemesClient.hpp"
#include "haylen/ui/ThemesProvider.hpp"

namespace haylen::lua::ui {

// The provider of the service `haylen.ui.Themes` that a Lua table gives, calling the method of the table with the name of each function. The themes that the GUIs draw with, among which the app picks the theme on screen by name. The UI keeps the name that the app picked, so it draws the theme `dark` once the last theme of that name leaves and shows a theme of the name again once one is added.
class ScriptedThemesProvider final : public haylen::ui::ThemesProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedThemesProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.Themes";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove", "setActive", "getActive", "isMoving"});
    }

    HaylenHandle add(std::string_view definition, std::string_view base, HaylenOwner owner) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, definition);
            haylen::lua::Stack::push(L, base);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle theme) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, theme);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void setActive(std::string_view name, const haylen::ui::ThemesClient::Change& options) override {
        // clang-format off
        runMethod("setActive", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            pushUiThemesChange(L, options);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    [[nodiscard]] std::string_view getActive() noexcept override {
        results.clear();
        std::string_view result{};
        try {
            // clang-format off
            runMethod("getActive", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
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
    static void pushUiThemesChange(lua_State* L, const haylen::ui::ThemesClient::Change& value) {
        lua_createtable(L, 0, 1);
        haylen::lua::Stack::push(L, value.seconds);
        lua_setfield(L, -2, "seconds");
    }

    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::ui
