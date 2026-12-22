// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `59a71bb04c4f5a831b96d4cedf89fb5a19a20b783c4549f760dda38763f0f1e5`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string_view>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/ui/NavigationScreenProvider.hpp"

namespace haylen::lua::ui {

// The provider of the interface `haylen.ui.NavigationScreen` that a Lua table gives, calling the method of the table with the name of each function. A screen of a plugin that the navigation shows in a stack, a tab, a split or a presentation. The navigation builds its GUI from the tree that the screen returns the first time it shows, keeps that GUI while the screen lives and tells the screen each step of its life, after which `remove` ends it and the navigation calls it no more.
class ScriptedNavigationScreenProvider final : public haylen::ui::NavigationScreenProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedNavigationScreenProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.NavigationScreen";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] const haylen::core::Variant& build() override {
        // clang-format off
        runMethod("build", [&](lua_State* L) {
            callMethod(L, 0, 1);
            buildResult = haylen::lua::VariantConverter::read(L, -1);
        });
        // clang-format on
        return buildResult;
    }

    void appear() noexcept override {
        try {
            // clang-format off
            runMethod("appear", [&](lua_State* L) {
                callMethod(L, 0, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void appeared() noexcept override {
        try {
            // clang-format off
            runMethod("appeared", [&](lua_State* L) {
                callMethod(L, 0, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void disappear() noexcept override {
        try {
            // clang-format off
            runMethod("disappear", [&](lua_State* L) {
                callMethod(L, 0, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void disappeared() noexcept override {
        try {
            // clang-format off
            runMethod("disappeared", [&](lua_State* L) {
                callMethod(L, 0, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void update(float deltaSeconds) noexcept override {
        try {
            // clang-format off
            runMethod("update", [&](lua_State* L) {
                haylen::lua::Stack::push(L, deltaSeconds);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    [[nodiscard]] bool back() noexcept override {
        bool result{};
        try {
            // clang-format off
            runMethod("back", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<bool>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void remove() noexcept override {
        try {
            // clang-format off
            runMethod("remove", [&](lua_State* L) {
                callMethod(L, 0, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

  private:
    haylen::core::Variant buildResult;
};

} // namespace haylen::lua::ui
