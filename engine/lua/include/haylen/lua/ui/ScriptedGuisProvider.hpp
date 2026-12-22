// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `8ceea002d2d5d8de4a00937b0f208407ce4c8cfacc647336c6bff26be7465dd5`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string_view>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/ui/GuisClient.hpp"
#include "haylen/ui/GuisProvider.hpp"

namespace haylen::lua::ui {

// The provider of the service `haylen.ui.Guis` that a Lua table gives, calling the method of the table with the name of each function. The GUIs of the app, each a tree of nodes that the UI lays out, draws and hands the input of the player.
class ScriptedGuisProvider final : public haylen::ui::GuisProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedGuisProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.Guis";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenHandle mount(const haylen::core::Variant& tree, const haylen::ui::GuisClient::Mount& options) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("mount", [&](lua_State* L) {
            haylen::lua::VariantConverter::push(L, tree);
            pushUiGuisMount(L, options);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void unmount(HaylenHandle gui) override {
        // clang-format off
        runMethod("unmount", [&](lua_State* L) {
            haylen::lua::Stack::push(L, gui);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void set(HaylenHandle gui, std::string_view node, const haylen::core::Variant& properties) override {
        // clang-format off
        runMethod("set", [&](lua_State* L) {
            haylen::lua::Stack::push(L, gui);
            haylen::lua::Stack::push(L, node);
            haylen::lua::VariantConverter::push(L, properties);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::math::Rect2D getBounds(HaylenHandle gui, std::string_view node) override {
        haylen::math::Rect2D result{};
        // clang-format off
        runMethod("getBounds", [&](lua_State* L) {
            haylen::lua::Stack::push(L, gui);
            haylen::lua::Stack::push(L, node);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1);
        });
        // clang-format on
        return result;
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

  private:
    static void pushUiGuisMount(lua_State* L, const haylen::ui::GuisClient::Mount& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.placement);
        lua_setfield(L, -2, "placement");
        haylen::lua::Stack::push(L, value.layer);
        lua_setfield(L, -2, "layer");
        haylen::lua::ContractValues::pushOwner(L, value.owner);
        lua_setfield(L, -2, "owner");
    }
};

} // namespace haylen::lua::ui
