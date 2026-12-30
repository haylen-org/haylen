// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `2f03123a27f793aecab1d7511c83b3f454ff381ec3026a2f8363cafcf26ca86a`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/core/ContractStruct.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/nodes/ComponentTypeClient.hpp"
#include "haylen/nodes/ComponentTypesClient.hpp"
#include "haylen/nodes/Phase.hpp"

namespace haylen::lua::nodes {

// The client of the service `haylen.nodes.ComponentTypes` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The component types that plugins add to the nodes of both dimensions, which apps add to nodes, saved scenes name and scripts find by name like the built-in types, such as `{"spinner": {"speed": 2}}` in the components of a node.
class ComponentTypesClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.nodes.ComponentTypes";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 6> methods{{
            {"add", &add},
            {"remove", &remove},
            {"emit", &emit},
            {"getEvents", &getEvents},
            {"listTypes", &listTypes},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::nodes::ComponentTypesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto description = readNodesComponentTypesDescription(L, 3, storage);
            const auto component = readNodesComponentTypeObject(L, 4);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 5);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(name, description, component, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::nodes::ComponentTypesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto component = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(component);
            return 0;
        });
        // clang-format on
    }

    static int emit(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::nodes::ComponentTypesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto tree = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            const auto node = haylen::lua::Stack::read<std::uint64_t>(L, 3);
            const auto type = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 4));
            const auto event = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 5));
            const auto value = haylen::lua::VariantConverter::read(L, 6);
            client.emit(tree, node, type, event, value);
            return 0;
        });
        // clang-format on
    }

    static int getEvents(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::nodes::ComponentTypesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto type = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto events = haylen::lua::ContractValues::readSink(L, 3, &pushCNodesComponentTypesEvent, storage);
            client.getEvents(type, events);
            return 0;
        });
        // clang-format on
    }

    static int listTypes(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::nodes::ComponentTypesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto types = haylen::lua::ContractValues::readSink(L, 2, &pushCNodesComponentTypesTypeEntry, storage);
            client.listTypes(types);
            return 0;
        });
        // clang-format on
    }

    static void pushCNodesComponentTypesEvent(lua_State* L, const void* value) {
        pushNodesComponentTypesEvent(L, haylen::core::ContractStruct::read<haylen::nodes::ComponentTypesClient::Event>(value));
    }

    static void pushCNodesComponentTypesTypeEntry(lua_State* L, const void* value) {
        pushNodesComponentTypesTypeEntry(L, haylen::core::ContractStruct::read<haylen::nodes::ComponentTypesClient::TypeEntry>(value));
    }

    static void pushNodesComponentTypesEvent(lua_State* L, const haylen::nodes::ComponentTypesClient::Event& value) {
        lua_createtable(L, 0, 1);
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
    }

    static void pushNodesComponentTypesTypeEntry(lua_State* L, const haylen::nodes::ComponentTypesClient::TypeEntry& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::Stack::push(L, value.type);
        lua_setfield(L, -2, "type");
        pushU32List(L, value.dimensions);
        lua_setfield(L, -2, "dimensions");
        haylen::lua::Stack::push(L, value.group);
        lua_setfield(L, -2, "group");
    }

    static void pushU32List(lua_State* L, std::span<const uint32_t> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, items[position]);
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    [[nodiscard]] static haylen::nodes::ComponentTypeClient readNodesComponentTypeObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.nodes.ComponentType", object)) {
            return haylen::nodes::ComponentTypeClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.nodes.ComponentType", "The interface \"haylen.nodes.ComponentType\" stays out of Lua. The values of a component of this interface are objects of a type that a plugin of C or C++ registers with its accessors, while a script adds its own component types with `nodes.addComponentType` of `haylen.nodes`, whose values the engine keeps and whose script runs once for each phase with every node that it ran. Implement it in the engine part of the plugin.");
        return haylen::nodes::ComponentTypeClient();
    }

    [[nodiscard]] static haylen::nodes::ComponentTypesClient::Description readNodesComponentTypesDescription(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::nodes::ComponentTypesClient::Description result;
        haylen::lua::ContractValues::readField(L, table, "type", [&] { result.type = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "dimensions", [&] { result.dimensions = readU32List(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "phases", [&] { result.phases = readNodesPhaseList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "group", [&] { result.group = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "events", [&] { result.events = readStringList(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static std::span<const uint32_t> readNodesPhaseList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<uint32_t> items = storage.makeItems<uint32_t>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = static_cast<std::uint32_t>(haylen::lua::Stack::read<haylen::nodes::Phase>(L, -1)); });
        }
        return items;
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
};

} // namespace haylen::lua::nodes
