// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `febbdd78c11d25856c4ad2da319935d81e0a0308037b8b86cc28c6f9d477cd99`.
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
#include "haylen/nodes/ComponentTypeClient.hpp"
#include "haylen/nodes/ComponentTypesClient.hpp"
#include "haylen/nodes/ComponentTypesProvider.hpp"
#include "haylen/nodes/Phase.hpp"

namespace haylen::lua::nodes {

// The provider of the service `haylen.nodes.ComponentTypes` that a Lua table gives, calling the method of the table with the name of each function. The component types that plugins add to the nodes of both dimensions, which apps add to nodes, saved scenes name and scripts find by name like the built-in types, such as `{"spinner": {"speed": 2}}` in the components of a node.
class ScriptedComponentTypesProvider final : public haylen::nodes::ComponentTypesProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedComponentTypesProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.nodes.ComponentTypes";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove", "emit", "getEvents"});
    }

    HaylenHandle add(std::string_view name, const haylen::nodes::ComponentTypesClient::Description& description, haylen::nodes::ComponentTypeClient component, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            pushNodesComponentTypesDescription(L, description);
            haylen::lua::ContractValues::pushObject(L, component.getObject(), "haylen.nodes.ComponentType", &lent);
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

    void emit(std::uint64_t tree, std::uint64_t node, std::string_view type, std::string_view event, const haylen::core::Variant& value) override {
        // clang-format off
        runMethod("emit", [&](lua_State* L) {
            haylen::lua::Stack::push(L, tree);
            haylen::lua::Stack::push(L, node);
            haylen::lua::Stack::push(L, type);
            haylen::lua::Stack::push(L, event);
            haylen::lua::VariantConverter::push(L, value);
            callMethod(L, 5, 0);
        });
        // clang-format on
    }

    void getEvents(std::string_view type, HaylenSink events) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        runMethod("getEvents", [&](lua_State* L) {
            haylen::lua::Stack::push(L, type);
            haylen::lua::ContractValues::pushSink(L, events, &writeNodesComponentTypesEvent, lent);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

    void listTypes(HaylenSink types) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        const bool given = tryMethod("listTypes", [&](lua_State* L) {
            haylen::lua::ContractValues::pushSink(L, types, &writeNodesComponentTypesTypeEntry, lent);
            callMethod(L, 1, 0);
        });
        // clang-format on
        if (!given) {
            haylen::nodes::ComponentTypesProvider::listTypes(types);
        }
    }

  private:
    static void pushNodesComponentTypesDescription(lua_State* L, const haylen::nodes::ComponentTypesClient::Description& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.type);
        lua_setfield(L, -2, "type");
        pushU32List(L, value.dimensions);
        lua_setfield(L, -2, "dimensions");
        pushNodesPhaseList(L, value.phases);
        lua_setfield(L, -2, "phases");
        haylen::lua::Stack::push(L, value.group);
        lua_setfield(L, -2, "group");
        pushStringList(L, value.events);
        lua_setfield(L, -2, "events");
    }

    static void pushNodesPhaseList(lua_State* L, std::span<const uint32_t> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, static_cast<haylen::nodes::Phase>(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushStringList(lua_State* L, std::span<const HaylenString> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushU32List(lua_State* L, std::span<const uint32_t> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, items[position]);
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    [[nodiscard]] static haylen::nodes::ComponentTypesClient::Event readNodesComponentTypesEvent(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::nodes::ComponentTypesClient::Event result;
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::nodes::ComponentTypesClient::TypeEntry readNodesComponentTypesTypeEntry(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::nodes::ComponentTypesClient::TypeEntry result;
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "type", [&] { result.type = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "dimensions", [&] { result.dimensions = readU32List(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "group", [&] { result.group = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static std::span<const uint32_t> readU32List(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<uint32_t> items = storage.makeItems<uint32_t>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        }
        return items;
    }

    static void writeNodesComponentTypesEvent(lua_State* L, int index, const HaylenSink& sink) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::nodes::ComponentTypesClient::Event value = readNodesComponentTypesEvent(L, index, storage);
        const HaylenNodesComponentTypesEvent converted = haylen::nodes::ComponentTypesClient::Event::toC(value);
        sink.write(sink.user, &converted);
    }

    static void writeNodesComponentTypesTypeEntry(lua_State* L, int index, const HaylenSink& sink) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::nodes::ComponentTypesClient::TypeEntry value = readNodesComponentTypesTypeEntry(L, index, storage);
        const HaylenNodesComponentTypesTypeEntry converted = haylen::nodes::ComponentTypesClient::TypeEntry::toC(value);
        sink.write(sink.user, &converted);
    }
};

} // namespace haylen::lua::nodes
