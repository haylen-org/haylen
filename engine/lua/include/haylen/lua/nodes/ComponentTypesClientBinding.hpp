// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `77acc9e5551dab9379bc8aeaaf97f848834c12600207241712560ba56f84f3a0`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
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
