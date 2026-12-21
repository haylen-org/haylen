// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `d10f4cf45ebdf4bc0c2202bd22f0394f88d5246a9e88a3ea5b2144bb52a0766e`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/ui/ComponentKindClient.hpp"
#include "haylen/ui/ComponentKindProvider.hpp"
#include "haylen/ui/PainterClient.hpp"

namespace haylen::lua::ui {

// The provider of the interface `haylen.ui.ComponentKind` that a Lua table gives, calling the method of the table with the name of each function. A kind of node that a plugin adds to the UI, such as a gauge or a waveform, whose nodes lay out and paint with the nodes of the built-in kinds. Each node holds an object of the registered type of the kind, which the kind makes and destroys, and whose properties the trees of the GUIs set through the accessors of the type. The object of the kind stays usable until it destroyed the last node it made.
class ScriptedComponentKind final : public haylen::ui::ComponentKindProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedComponentKind() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.ComponentKind";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenInstance create(const haylen::ui::ComponentKindClient::Node& options) override {
        HaylenInstance result{};
        // clang-format off
        runMethod("create", [&](lua_State* L) {
            pushUiComponentKindNode(L, options);
            callMethod(L, 1, 1);
            result = haylen::lua::ContractValues::readInstance(L, -1);
        });
        // clang-format on
        return result;
    }

    void destroy(HaylenInstance node) noexcept override {
        try {
            // clang-format off
            runMethod("destroy", [&](lua_State* L) {
                haylen::lua::ContractValues::pushInstance(L, node);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    [[nodiscard]] haylen::math::Vec2 measure(HaylenInstance node, haylen::math::Vec2 available) override {
        haylen::math::Vec2 result{};
        // clang-format off
        runMethod("measure", [&](lua_State* L) {
            haylen::lua::ContractValues::pushInstance(L, node);
            haylen::lua::Stack::push(L, available);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
        });
        // clang-format on
        return result;
    }

    void arrange(HaylenInstance node, haylen::math::Rect2D bounds) override {
        // clang-format off
        runMethod("arrange", [&](lua_State* L) {
            haylen::lua::ContractValues::pushInstance(L, node);
            haylen::lua::Stack::push(L, bounds);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void paint(HaylenInstance node, haylen::ui::PainterClient painter, haylen::math::Rect2D bounds) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        runMethod("paint", [&](lua_State* L) {
            haylen::lua::ContractValues::pushInstance(L, node);
            haylen::lua::ContractValues::pushObject(L, painter.getObject(), "haylen.ui.Painter", &lent);
            haylen::lua::Stack::push(L, bounds);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

  private:
    static void pushUiComponentKindNode(lua_State* L, const haylen::ui::ComponentKindClient::Node& value) {
        lua_createtable(L, 0, 1);
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
    }
};

} // namespace haylen::lua::ui
