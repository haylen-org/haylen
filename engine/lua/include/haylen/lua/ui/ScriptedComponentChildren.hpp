// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `63d0d65ab517a8a12643ba1e4b038806ca0ac65335ec5bc7fbfe6e6f5c038dd5`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/ui/ComponentChildrenProvider.hpp"

namespace haylen::lua::ui {

// The provider of the interface `haylen.ui.ComponentChildren` that a Lua table gives, calling the method of the table with the name of each function. The children of a node of a kind of a plugin, which the UI hands the kind while it measures and arranges the node, in the order of the tree.
class ScriptedComponentChildren final : public haylen::ui::ComponentChildrenProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedComponentChildren() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.ComponentChildren";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::uint32_t getCount() noexcept override {
        std::uint32_t result{};
        try {
            // clang-format off
            runMethod("getCount", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<std::uint32_t>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] haylen::math::Vec2 measure(std::uint32_t index, haylen::math::Vec2 available) override {
        haylen::math::Vec2 result{};
        // clang-format off
        runMethod("measure", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            haylen::lua::Stack::push(L, available);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
        });
        // clang-format on
        return result;
    }

    void place(std::uint32_t index, haylen::math::Rect2D bounds) override {
        // clang-format off
        runMethod("place", [&](lua_State* L) {
            haylen::lua::Stack::push(L, index);
            haylen::lua::Stack::push(L, bounds);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::ui
