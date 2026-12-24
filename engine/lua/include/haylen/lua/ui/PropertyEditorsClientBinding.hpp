// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `312247019b0badcc22a405367fd57635f40fd37a61bff6dc247bbf5050d7b9b9`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/lua/ui/ScriptedPropertyEditorProvider.hpp"
#include "haylen/ui/PropertyEditorClient.hpp"
#include "haylen/ui/PropertyEditorsClient.hpp"

namespace haylen::lua::ui {

// The client of the service `haylen.ui.PropertyEditors` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The editors that tools, such as the `inspector`, show the values of properties with, those of the engine for every kind of value and every value of a style and those that apps and plugins add. The editor of the name of a property answers before the editors of its type, and among the editors that match, the one added last that accepts the value answers.
class PropertyEditorsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.PropertyEditors";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"add", &add},
            {"remove", &remove},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::PropertyEditorsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto match = readUiPropertyEditorsMatch(L, 2, storage);
            const auto cell = haylen::lua::VariantConverter::read(L, 3);
            const auto editor = readUiPropertyEditorObject(L, 4, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 5);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(match, cell, editor, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::PropertyEditorsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto editor = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(editor);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::ui::PropertyEditorClient readUiPropertyEditorObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.ui.PropertyEditor", object)) {
            return haylen::ui::PropertyEditorClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::ui::ScriptedPropertyEditorProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.ui.PropertyEditor", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::ui::PropertyEditorClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.ui.PropertyEditor");
        return haylen::ui::PropertyEditorClient();
    }

    [[nodiscard]] static haylen::ui::PropertyEditorsClient::Match readUiPropertyEditorsMatch(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::PropertyEditorsClient::Match result;
        haylen::lua::ContractValues::readField(L, table, "type", [&] { result.type = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "property", [&] { result.property = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }
};

} // namespace haylen::lua::ui
