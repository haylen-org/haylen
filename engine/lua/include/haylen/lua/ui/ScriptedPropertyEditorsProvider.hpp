// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `ab14186ba10f9b539d916b71a024b404fbe37b4c2fa991a9b6ca9953455c89b0`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/ui/PropertyEditorClient.hpp"
#include "haylen/ui/PropertyEditorsClient.hpp"
#include "haylen/ui/PropertyEditorsProvider.hpp"

namespace haylen::lua::ui {

// The provider of the service `haylen.ui.PropertyEditors` that a Lua table gives, calling the method of the table with the name of each function. The editors that tools, such as the `inspector`, show the values of properties with, those of the engine for every kind of value and every value of a style and those that apps and plugins add. The editor of the name of a property answers before the editors of its type, and among the editors that match, the one added last that accepts the value answers.
class ScriptedPropertyEditorsProvider final : public haylen::ui::PropertyEditorsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedPropertyEditorsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.PropertyEditors";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove"});
    }

    HaylenHandle add(const haylen::ui::PropertyEditorsClient::Match& match, const haylen::core::Variant& cell, haylen::ui::PropertyEditorClient editor, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            pushUiPropertyEditorsMatch(L, match);
            haylen::lua::VariantConverter::push(L, cell);
            haylen::lua::ContractValues::pushObject(L, editor.getObject(), "haylen.ui.PropertyEditor", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 4, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle editor) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, editor);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

  private:
    static void pushUiPropertyEditorsMatch(lua_State* L, const haylen::ui::PropertyEditorsClient::Match& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.type);
        lua_setfield(L, -2, "type");
        haylen::lua::Stack::push(L, value.property);
        lua_setfield(L, -2, "property");
    }
};

} // namespace haylen::lua::ui
