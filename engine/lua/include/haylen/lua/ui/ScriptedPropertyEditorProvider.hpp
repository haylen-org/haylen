// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `96ba5bf77ba1837d402c91c5cf77f15d7b14d97d3cd51a24f4767ee57784a45b`.
#pragma once

#include <cstddef>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/ui/PropertyEditorClient.hpp"
#include "haylen/ui/PropertyEditorProvider.hpp"

namespace haylen::lua::ui {

// The provider of the interface `haylen.ui.PropertyEditor` that a Lua table gives, calling the method of the table with the name of each function. An editor that tools, such as the `inspector`, show a value with in the row of its property. The tool builds the cell that the editor was added with, puts the fields that `show` returns into the nodes that bind them, and hands `read` each field that the person changes.
class ScriptedPropertyEditorProvider final : public haylen::ui::PropertyEditorProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedPropertyEditorProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.PropertyEditor";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"accepts", "show", "read"});
    }

    [[nodiscard]] bool accepts(const haylen::ui::PropertyEditorClient::Field& field, const haylen::core::Variant& value) override {
        bool result{};
        // clang-format off
        runMethod("accepts", [&](lua_State* L) {
            pushUiPropertyEditorField(L, field);
            haylen::lua::VariantConverter::push(L, value);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] const haylen::core::Variant& show(const haylen::ui::PropertyEditorClient::Field& field, const haylen::core::Variant& value) override {
        // clang-format off
        runMethod("show", [&](lua_State* L) {
            pushUiPropertyEditorField(L, field);
            haylen::lua::VariantConverter::push(L, value);
            callMethod(L, 2, 1);
            showResult = haylen::lua::VariantConverter::read(L, -1);
        });
        // clang-format on
        return showResult;
    }

    [[nodiscard]] const haylen::core::Variant& read(const haylen::ui::PropertyEditorClient::Field& field, const haylen::core::Variant& current, std::string_view changed, const haylen::core::Variant& value) override {
        // clang-format off
        runMethod("read", [&](lua_State* L) {
            pushUiPropertyEditorField(L, field);
            haylen::lua::VariantConverter::push(L, current);
            haylen::lua::Stack::push(L, changed);
            haylen::lua::VariantConverter::push(L, value);
            callMethod(L, 4, 1);
            readResult = haylen::lua::VariantConverter::read(L, -1);
        });
        // clang-format on
        return readResult;
    }

  private:
    static void pushStringList(lua_State* L, std::span<const HaylenString> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushUiPropertyEditorField(lua_State* L, const haylen::ui::PropertyEditorClient::Field& value) {
        lua_createtable(L, 0, 8);
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::Stack::push(L, value.type);
        lua_setfield(L, -2, "type");
        haylen::lua::Stack::push(L, value.readOnly);
        lua_setfield(L, -2, "readOnly");
        haylen::lua::Stack::push(L, value.minimum);
        lua_setfield(L, -2, "minimum");
        haylen::lua::Stack::push(L, value.maximum);
        lua_setfield(L, -2, "maximum");
        haylen::lua::Stack::push(L, value.step);
        lua_setfield(L, -2, "step");
        haylen::lua::Stack::push(L, value.unit);
        lua_setfield(L, -2, "unit");
        pushStringList(L, value.choices);
        lua_setfield(L, -2, "choices");
    }

    haylen::core::Variant showResult;
    haylen::core::Variant readResult;
};

} // namespace haylen::lua::ui
