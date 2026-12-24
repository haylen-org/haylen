#pragma once

#include <array>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "nodes/ComponentScript.hpp"
#include "nodes/ScriptedComponentType.hpp"

namespace haylen::lua {

template <> struct Type<haylen::nodes::Component> {
    static constexpr const char* kName = "haylen.Component";
    using Storage = haylen::nodes::Component;
};

} // namespace haylen::lua

namespace haylen::lua::nodes {

// Installs the `Component` class that the node trees of both dimensions share, and the methods of nodes that reach their components, which the members of every node hold.
class ComponentBinding final {
  public:
    // Installs the class once.
    static void install(lua_State* L);

    static void push(lua_State* L, const haylen::nodes::Component& component);

    // Returns the registered component type with the name at the index, or null for a name that no type has.
    [[nodiscard]] static std::shared_ptr<const haylen::nodes::ComponentType> findType(lua_State* L, int index);

    // Returns the registered component type with the name at the index, or raises an error that names it.
    [[nodiscard]] static std::shared_ptr<const haylen::nodes::ComponentType> checkType(lua_State* L, int index);

    // Reads a table of the properties of a component by name into the JSON of a saved component, so a Lua table and a saved scene add a component alike.
    [[nodiscard]] static haylen::core::Json readOptions(lua_State* L, int index, const haylen::nodes::ComponentType& type);

    // Lists every registered type as `{name, dimensions, phases, properties, events}`, each property as `{name, kind, unit, saved}`.
    static int types(lua_State* L);

    // Adds the component type of Lua that the table at index 1 describes, with the options of an owner at index 2, and pushes the connection that removes it.
    static int addType(lua_State* L);

    // The methods `addComponent`, `component`, `components`, `removeComponent`, `saveComponents` and `loadComponents` of the node of either dimension at the first argument.
    static int addComponent(lua_State* L);
    static int component(lua_State* L);
    static int components(lua_State* L);
    static int removeComponent(lua_State* L);
    static int saveComponents(lua_State* L);
    static int loadComponents(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 6> kTypeFields{"name", "dimensions", "phases", "properties", "emits", "run"};

    [[nodiscard]] static ScriptedComponentType::Definition readType(lua_State* L, int index);

    // Gives the type the phases of its function `run`, the update without any, and those of its hooks.
    static void setPhases(ScriptedComponentType::Definition& definition, bool batched, const ComponentScript& script);
    [[nodiscard]] static const haylen::core::TypeDescriptor::Property& checkProperty(const haylen::nodes::ComponentType& type, std::string_view name);
    static int get(lua_State* L);
    static int set(lua_State* L);
    static int save(lua_State* L);
    static int remove(lua_State* L);

    // Calls the listener on an event of the component, with the values of the scripts for a type of the engine and with the value of the event for any other.
    static int on(lua_State* L);
    static int emit(lua_State* L);
    static int type(lua_State* L);
    static int node(lua_State* L);
    static int instance(lua_State* L);
    static int valid(lua_State* L);
};

} // namespace haylen::lua::nodes
