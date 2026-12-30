// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `5da6e99ca53f225ecbd85c6687c7641211f4103de7ba82e525be3d05679b30e8`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/ui/ScreenProvider.hpp"

namespace haylen::lua::ui {

// The provider of the interface `haylen.ui.Screen` that a Lua table gives, calling the method of the table with the name of each function. A screen of a plugin that the navigation shows in a stack, a tab, a split or a presentation. The navigation builds its GUI from the tree that the screen returns the first time it shows, keeps that GUI while the screen lives and tells the screen each step of its life, after which `remove` ends it and the navigation calls it no more.
class ScriptedScreenProvider final : public haylen::ui::ScreenProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedScreenProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.Screen";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"build"});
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
            const bool given = tryMethod("appear", [&](lua_State* L) {
                callMethod(L, 0, 0);
            });
            // clang-format on
            if (!given) {
                haylen::ui::ScreenProvider::appear();
            }
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void appeared() noexcept override {
        try {
            // clang-format off
            const bool given = tryMethod("appeared", [&](lua_State* L) {
                callMethod(L, 0, 0);
            });
            // clang-format on
            if (!given) {
                haylen::ui::ScreenProvider::appeared();
            }
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void disappear() noexcept override {
        try {
            // clang-format off
            const bool given = tryMethod("disappear", [&](lua_State* L) {
                callMethod(L, 0, 0);
            });
            // clang-format on
            if (!given) {
                haylen::ui::ScreenProvider::disappear();
            }
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void disappeared() noexcept override {
        try {
            // clang-format off
            const bool given = tryMethod("disappeared", [&](lua_State* L) {
                callMethod(L, 0, 0);
            });
            // clang-format on
            if (!given) {
                haylen::ui::ScreenProvider::disappeared();
            }
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void update(float deltaSeconds) noexcept override {
        try {
            // clang-format off
            const bool given = tryMethod("update", [&](lua_State* L) {
                haylen::lua::Stack::push(L, deltaSeconds);
                callMethod(L, 1, 0);
            });
            // clang-format on
            if (!given) {
                haylen::ui::ScreenProvider::update(deltaSeconds);
            }
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    [[nodiscard]] bool back() noexcept override {
        bool result{};
        try {
            // clang-format off
            const bool given = tryMethod("back", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<bool>(L, -1);
            });
            // clang-format on
            if (!given) {
                return haylen::ui::ScreenProvider::back();
            }
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void remove() noexcept override {
        try {
            // clang-format off
            const bool given = tryMethod("remove", [&](lua_State* L) {
                callMethod(L, 0, 0);
            });
            // clang-format on
            if (!given) {
                haylen::ui::ScreenProvider::remove();
            }
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    [[nodiscard]] std::string_view getName() noexcept override {
        results.clear();
        std::string_view result{};
        try {
            // clang-format off
            const bool given = tryMethod("getName", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
            });
            // clang-format on
            if (!given) {
                return haylen::ui::ScreenProvider::getName();
            }
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

  private:
    haylen::core::Variant buildResult;
    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::ui
