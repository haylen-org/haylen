// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `0a55082863f923b8a515161823d958bfc4baa0a52281fcc215c2b481678cffa3`.
#pragma once

#include <exception>
#include <string>
#include <string_view>

#include "haylen/debug/InspectorProvider.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::debug {

// The provider of `haylen.debug.Inspector` that the Lua part of a plugin gives through the table that its plugin file provides under the name of the service, calling the method of the table with the name of each function. The inspector, which lists and edits the values of the scenes, the autoloads, the watched values, the globals, the selection and the native objects of the app by path, such as `scenes.1`, and shows them in its window, in development runs and wherever the setting `debug.console` of `haylen.json` turns it on.
class ScriptedInspector final : public haylen::debug::InspectorProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedInspector() noexcept : ScriptedProvider(kService) {}

    static constexpr std::string_view kService = "haylen.debug.Inspector";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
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
        // clang-format off
        runMethod("list", [&](lua_State* L) {
            haylen::lua::Stack::push(L, path);
            callMethod(L, 1, 1);
            listResult = haylen::lua::Stack::read<std::string>(L, -1);
        });
        // clang-format on
        return listResult;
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
    std::string listResult;
};

} // namespace haylen::lua::debug
