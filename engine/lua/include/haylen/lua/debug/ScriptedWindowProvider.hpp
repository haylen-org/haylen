// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `ad9079c4189c6cf94dfa26a2bc6097f6701f15c2fa451ace81c9621fbb6518c0`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/debug/WindowProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::debug {

// The provider of the interface `haylen.debug.Window` that a Lua table gives, calling the method of the table with the name of each function. A window of the debug tools, which shows in the debug layer of the UI, over every other layer, with the look of the debug theme, a title bar that moves it and closes it and a body that scrolls. The window gives the nodes of its body as the trees of `haylen.ui` and hears what they report.
class ScriptedWindowProvider final : public haylen::debug::WindowProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedWindowProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.debug.Window";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"getTitle", "isShown", "getRevision", "getBody", "hear", "close"});
    }

    [[nodiscard]] std::string_view getTitle() noexcept override {
        results.clear();
        std::string_view result{};
        try {
            // clang-format off
            runMethod("getTitle", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] bool isShown() noexcept override {
        bool result{};
        try {
            // clang-format off
            runMethod("isShown", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<bool>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] std::uint64_t getRevision() noexcept override {
        std::uint64_t result{};
        try {
            // clang-format off
            runMethod("getRevision", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<std::uint64_t>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] std::string_view getBody() override {
        results.clear();
        std::string_view result{};
        // clang-format off
        runMethod("getBody", [&](lua_State* L) {
            callMethod(L, 0, 1);
            result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        });
        // clang-format on
        return result;
    }

    void hear(std::string_view node, std::string_view event) override {
        // clang-format off
        runMethod("hear", [&](lua_State* L) {
            haylen::lua::Stack::push(L, node);
            haylen::lua::Stack::push(L, event);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void close() noexcept override {
        try {
            // clang-format off
            runMethod("close", [&](lua_State* L) {
                callMethod(L, 0, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

  private:
    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::debug
