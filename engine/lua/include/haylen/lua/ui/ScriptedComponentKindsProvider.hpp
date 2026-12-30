// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `3096e8bd7995b068dc868928c628542f13d79392c718c46fb21a89c7a364e5e4`.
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
#include "haylen/ui/ComponentKindClient.hpp"
#include "haylen/ui/ComponentKindsClient.hpp"
#include "haylen/ui/ComponentKindsProvider.hpp"

namespace haylen::lua::ui {

// The provider of the service `haylen.ui.ComponentKinds` that a Lua table gives, calling the method of the table with the name of each function. The kinds of nodes that plugins add to the UI, which the trees of the GUIs name like the built-in kinds, such as `{"kind": "gauge", "level": 0.5}`, and the kinds that replace a built-in kind of the same name while they live. A kind of a plugin or an app that takes the name of a built-in kind without replacing it answers that name, and the full name, such as `haylen.button`, always means the built-in kind or the one that replaces it.
class ScriptedComponentKindsProvider final : public haylen::ui::ComponentKindsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedComponentKindsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.ComponentKinds";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove"});
    }

    HaylenHandle add(std::string_view kind, const haylen::ui::ComponentKindsClient::Description& description, haylen::ui::ComponentKindClient component, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, kind);
            pushUiComponentKindsDescription(L, description);
            haylen::lua::ContractValues::pushObject(L, component.getObject(), "haylen.ui.ComponentKind", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 4, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle component) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, component);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void emit(HaylenInstance node, std::string_view event, const haylen::core::Variant& value) override {
        // clang-format off
        const bool given = tryMethod("emit", [&](lua_State* L) {
            haylen::lua::ContractValues::pushInstance(L, node);
            haylen::lua::Stack::push(L, event);
            haylen::lua::VariantConverter::push(L, value);
            callMethod(L, 3, 0);
        });
        // clang-format on
        if (!given) {
            haylen::ui::ComponentKindsProvider::emit(node, event, value);
        }
    }

    void listKinds(HaylenSink kinds) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        const bool given = tryMethod("listKinds", [&](lua_State* L) {
            haylen::lua::ContractValues::pushSink(L, kinds, &writeUiComponentKindsKindEntry, lent);
            callMethod(L, 1, 0);
        });
        // clang-format on
        if (!given) {
            haylen::ui::ComponentKindsProvider::listKinds(kinds);
        }
    }

  private:
    static void pushStringList(lua_State* L, std::span<const HaylenString> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushUiComponentKindsDescription(lua_State* L, const haylen::ui::ComponentKindsClient::Description& value) {
        lua_createtable(L, 0, 10);
        haylen::lua::Stack::push(L, value.type);
        lua_setfield(L, -2, "type");
        haylen::lua::Stack::push(L, value.childLimit);
        lua_setfield(L, -2, "childLimit");
        pushStringList(L, value.parts);
        lua_setfield(L, -2, "parts");
        haylen::lua::VariantConverter::push(L, value.styleProperties);
        lua_setfield(L, -2, "styleProperties");
        haylen::lua::VariantConverter::push(L, value.styles);
        lua_setfield(L, -2, "styles");
        haylen::lua::Stack::push(L, value.focusable);
        lua_setfield(L, -2, "focusable");
        haylen::lua::Stack::push(L, value.replaces);
        lua_setfield(L, -2, "replaces");
        haylen::lua::ContractValues::pushObject(L, value.control.getObject(), "haylen.ui.ComponentControl");
        lua_setfield(L, -2, "control");
        pushStringList(L, value.events);
        lua_setfield(L, -2, "events");
        pushStringList(L, value.playerProperties);
        lua_setfield(L, -2, "playerProperties");
    }

    [[nodiscard]] static haylen::ui::ComponentKindsClient::KindEntry readUiComponentKindsKindEntry(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::ComponentKindsClient::KindEntry result;
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "type", [&] { result.type = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "builtIn", [&] { result.builtIn = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }

    static void writeUiComponentKindsKindEntry(lua_State* L, int index, const HaylenSink& sink) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::ui::ComponentKindsClient::KindEntry value = readUiComponentKindsKindEntry(L, index, storage);
        const HaylenUiComponentKindsKindEntry converted = haylen::ui::ComponentKindsClient::KindEntry::toC(value);
        sink.write(sink.user, &converted);
    }
};

} // namespace haylen::lua::ui
