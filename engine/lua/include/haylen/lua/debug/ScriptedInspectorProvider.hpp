// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `d589332b2d8a08cdbe5241c75373c819b598b332948f90958dc477aa91fcc766`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/debug/InspectorProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::debug {

// The provider of the service `haylen.debug.Inspector` that a Lua table gives, calling the method of the table with the name of each function. The inspector, which lists and edits the values of the scenes, the autoloads, the watched values, the globals, the selection and the native objects of the app by path, such as `scenes.1`, and shows them in its window, in development runs and wherever the setting `debug.console` of `haylen.json` turns it on.
class ScriptedInspectorProvider final : public haylen::debug::InspectorProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedInspectorProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.debug.Inspector";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"setVisible", "isVisible", "list", "set"});
    }

    void setVisible(bool visible) override {
        // clang-format off
        runMethod("setVisible", [&](lua_State* L) {
            haylen::lua::Stack::push(L, visible);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] bool isVisible() noexcept override {
        bool result{};
        try {
            // clang-format off
            runMethod("isVisible", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<bool>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] std::string_view list(std::string_view path) override {
        results.clear();
        std::string_view result{};
        // clang-format off
        runMethod("list", [&](lua_State* L) {
            haylen::lua::Stack::push(L, path);
            callMethod(L, 1, 1);
            result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        });
        // clang-format on
        return result;
    }

    void set(std::string_view path, std::string_view value) override {
        // clang-format off
        runMethod("set", [&](lua_State* L) {
            haylen::lua::Stack::push(L, path);
            haylen::lua::Stack::push(L, value);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

  private:
    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::debug
