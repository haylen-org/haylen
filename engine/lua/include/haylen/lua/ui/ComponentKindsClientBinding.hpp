// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `9cb2015d3f04fc9be8778f90414c6c0824bf2bcc930bac97386a77bc299ad166`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <memory>
#include <span>
#include <string>

#include "haylen/core/ContractStruct.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/lua/ui/ScriptedComponentControlProvider.hpp"
#include "haylen/lua/ui/ScriptedComponentKindProvider.hpp"
#include "haylen/ui/ComponentControlClient.hpp"
#include "haylen/ui/ComponentKindClient.hpp"
#include "haylen/ui/ComponentKindsClient.hpp"

namespace haylen::lua::ui {

// The client of the service `haylen.ui.ComponentKinds` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The kinds of nodes that plugins add to the UI, which the trees of the GUIs name like the built-in kinds, such as `{"kind": "gauge", "level": 0.5}`, and the kinds that replace a built-in kind of the same name while they live. A kind of a plugin or an app that takes the name of a built-in kind without replacing it answers that name, and the full name, such as `haylen.button`, always means the built-in kind or the one that replaces it.
class ComponentKindsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.ComponentKinds";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 5> methods{{
            {"add", &add},
            {"remove", &remove},
            {"emit", &emit},
            {"listKinds", &listKinds},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::ComponentKindsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto kind = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto description = readUiComponentKindsDescription(L, 3, storage);
            const auto component = readUiComponentKindObject(L, 4, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 5);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(kind, description, component, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::ComponentKindsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto component = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(component);
            return 0;
        });
        // clang-format on
    }

    static int emit(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::ComponentKindsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto node = haylen::lua::ContractValues::readInstance(L, 2);
            const auto event = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto value = haylen::lua::VariantConverter::read(L, 4);
            client.emit(node, event, value);
            return 0;
        });
        // clang-format on
    }

    static int listKinds(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::ComponentKindsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto kinds = haylen::lua::ContractValues::readSink(L, 2, &pushCUiComponentKindsKindEntry, storage);
            client.listKinds(kinds);
            return 0;
        });
        // clang-format on
    }

    static void pushCUiComponentKindsKindEntry(lua_State* L, const void* value) {
        pushUiComponentKindsKindEntry(L, haylen::core::ContractStruct::read<haylen::ui::ComponentKindsClient::KindEntry>(value));
    }

    static void pushUiComponentKindsKindEntry(lua_State* L, const haylen::ui::ComponentKindsClient::KindEntry& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::Stack::push(L, value.type);
        lua_setfield(L, -2, "type");
        haylen::lua::Stack::push(L, value.builtIn);
        lua_setfield(L, -2, "builtIn");
    }

    [[nodiscard]] static std::span<const HaylenString> readStringList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenString> items = storage.makeItems<HaylenString>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::core::ContractValues::toC(storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1))); });
        }
        return items;
    }

    [[nodiscard]] static haylen::ui::ComponentControlClient readUiComponentControlObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.ui.ComponentControl", object)) {
            return haylen::ui::ComponentControlClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::ui::ScriptedComponentControlProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.ui.ComponentControl", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::ui::ComponentControlClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.ui.ComponentControl");
        return haylen::ui::ComponentControlClient();
    }

    [[nodiscard]] static haylen::ui::ComponentKindClient readUiComponentKindObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.ui.ComponentKind", object)) {
            return haylen::ui::ComponentKindClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::ui::ScriptedComponentKindProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.ui.ComponentKind", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::ui::ComponentKindClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.ui.ComponentKind");
        return haylen::ui::ComponentKindClient();
    }

    [[nodiscard]] static haylen::ui::ComponentKindsClient::Description readUiComponentKindsDescription(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::ui::ComponentKindsClient::Description result;
        haylen::lua::ContractValues::readField(L, table, "type", [&] { result.type = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "childLimit", [&] { result.childLimit = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "parts", [&] { result.parts = readStringList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "styleProperties", [&] { result.styleProperties = haylen::lua::VariantConverter::read(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "styles", [&] { result.styles = haylen::lua::VariantConverter::read(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "focusable", [&] { result.focusable = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "replaces", [&] { result.replaces = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "control", [&] { result.control = readUiComponentControlObject(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "events", [&] { result.events = readStringList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "playerProperties", [&] { result.playerProperties = readStringList(L, -1, storage); });
        return result;
    }
};

} // namespace haylen::lua::ui
