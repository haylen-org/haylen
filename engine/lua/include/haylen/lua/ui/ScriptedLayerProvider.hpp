// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `06f72c1ba6a1c98847734916026c157bf95a068b9a6ac4da9076c7429e923d90`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/ui/LayerClient.hpp"
#include "haylen/ui/LayerProvider.hpp"
#include "haylen/ui/PainterClient.hpp"

namespace haylen::lua::ui {

// The provider of the interface `haylen.ui.Layer` that a Lua table gives, calling the method of the table with the name of each function. A layer of a plugin in the layer stack of the UI, which draws above or below the GUIs of the app by its order and hears the input that the layers above it leave, such as the GUI of a tool that a plugin draws itself. The first layer that takes an event ends its way down, and a layer that takes a press keeps every later event of that pointer, key or action until it is released.
class ScriptedLayerProvider final : public haylen::ui::LayerProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedLayerProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.Layer";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] bool hitTest(haylen::math::Vec2 point) noexcept override {
        bool result{};
        try {
            // clang-format off
            runMethod("hitTest", [&](lua_State* L) {
                haylen::lua::Stack::push(L, point);
                callMethod(L, 1, 1);
                result = haylen::lua::Stack::read<bool>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] bool handlePointer(const haylen::ui::LayerClient::Pointer& event) override {
        bool result{};
        // clang-format off
        runMethod("handlePointer", [&](lua_State* L) {
            pushUiLayerPointer(L, event);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] bool handleKey(const haylen::ui::LayerClient::Key& event) override {
        bool result{};
        // clang-format off
        runMethod("handleKey", [&](lua_State* L) {
            pushUiLayerKey(L, event);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] bool handleAction(const haylen::ui::LayerClient::Action& event) override {
        bool result{};
        // clang-format off
        runMethod("handleAction", [&](lua_State* L) {
            pushUiLayerAction(L, event);
            callMethod(L, 1, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        return result;
    }

    void draw(haylen::ui::PainterClient painter) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        runMethod("draw", [&](lua_State* L) {
            haylen::lua::ContractValues::pushObject(L, painter.getObject(), "haylen.ui.Painter", &lent);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] bool isAnimating() noexcept override {
        bool result{};
        try {
            // clang-format off
            runMethod("isAnimating", [&](lua_State* L) {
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
    static void pushUiLayerAction(lua_State* L, const haylen::ui::LayerClient::Action& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.action);
        lua_setfield(L, -2, "action");
        haylen::lua::Stack::push(L, value.down);
        lua_setfield(L, -2, "down");
        haylen::lua::Stack::push(L, value.cancelled);
        lua_setfield(L, -2, "cancelled");
    }

    static void pushUiLayerKey(lua_State* L, const haylen::ui::LayerClient::Key& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.key);
        lua_setfield(L, -2, "key");
        haylen::lua::Stack::push(L, value.down);
        lua_setfield(L, -2, "down");
        haylen::lua::Stack::push(L, value.repeat);
        lua_setfield(L, -2, "repeat");
        haylen::lua::Stack::push(L, value.modifiers);
        lua_setfield(L, -2, "modifiers");
        haylen::lua::Stack::push(L, value.cancelled);
        lua_setfield(L, -2, "cancelled");
    }

    static void pushUiLayerPointer(lua_State* L, const haylen::ui::LayerClient::Pointer& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.phase);
        lua_setfield(L, -2, "phase");
        haylen::lua::Stack::push(L, value.id);
        lua_setfield(L, -2, "id");
        haylen::lua::Stack::push(L, value.device);
        lua_setfield(L, -2, "device");
        haylen::lua::Stack::push(L, value.position);
        lua_setfield(L, -2, "position");
        haylen::lua::Stack::push(L, value.scroll);
        lua_setfield(L, -2, "scroll");
    }
};

} // namespace haylen::lua::ui
