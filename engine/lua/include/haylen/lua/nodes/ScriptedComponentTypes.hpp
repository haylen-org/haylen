// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `b63b0f2a833d3a208e47cf47233d52120a60164bd4abab5ba6f3bf96b1a127f6`.
#pragma once

#include <cstddef>
#include <lua.hpp>
#include <span>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/nodes/ComponentTypeClient.hpp"
#include "haylen/nodes/ComponentTypesClient.hpp"
#include "haylen/nodes/ComponentTypesProvider.hpp"
#include "haylen/nodes/Phase.hpp"

namespace haylen::lua::nodes {

// The provider of the service `haylen.nodes.ComponentTypes` that a Lua table gives, calling the method of the table with the name of each function. The component types that plugins add to the nodes of both dimensions, which apps add to nodes, saved scenes name and scripts find by name like the built-in types, such as `{"spinner": {"speed": 2}}` in the components of a node.
class ScriptedComponentTypes final : public haylen::nodes::ComponentTypesProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedComponentTypes() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.nodes.ComponentTypes";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, const haylen::nodes::ComponentTypesClient::Description& description, haylen::nodes::ComponentTypeClient component, HaylenOwner owner) override {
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

  private:
    static void pushNodesComponentTypesDescription(lua_State* L, const haylen::nodes::ComponentTypesClient::Description& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.type);
        lua_setfield(L, -2, "type");
        pushU32List(L, value.dimensions);
        lua_setfield(L, -2, "dimensions");
        pushNodesPhaseList(L, value.phases);
        lua_setfield(L, -2, "phases");
        haylen::lua::Stack::push(L, value.group);
        lua_setfield(L, -2, "group");
    }

    static void pushNodesPhaseList(lua_State* L, std::span<const uint32_t> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, static_cast<haylen::nodes::Phase>(items[position]));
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
};

} // namespace haylen::lua::nodes
