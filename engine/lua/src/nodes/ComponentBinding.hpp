#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/core/Json.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/nodes/Dimension.hpp"
#include "haylen/nodes/Node.hpp"

namespace haylen::lua {

template <> struct Type<haylen::nodes::Component> {
    static constexpr const char* kName = "haylen.Component";
    using Storage = haylen::nodes::Component;
};

} // namespace haylen::lua

namespace haylen::lua::nodes {

// Installs the `Component` class that the node trees of both dimensions share, and the methods of nodes that reach their components, which each module of nodes adds to its node class for the userdata of its nodes.
class ComponentBinding final {
  public:
    // Pushes the userdata of a node of the dimension, which the module of that dimension hands over as it installs.
    using NodePusher = void (*)(lua_State* L, const haylen::nodes::Node& node);

    // Installs the class once and takes the pusher of the nodes of the dimension, so `component.node` pushes the node of its own dimension.
    static void install(lua_State* L, haylen::nodes::Dimension dimension, NodePusher pusher);

    static void push(lua_State* L, const haylen::nodes::Component& component);

    // Returns the registered component type with the name at the index, or raises an error that names it.
    [[nodiscard]] static std::shared_ptr<const haylen::nodes::ComponentType> checkType(lua_State* L, int index);

    // Reads a table of the properties of a component by name into the JSON of a saved component, so a Lua table and a saved scene add a component alike.
    [[nodiscard]] static haylen::core::Json readOptions(lua_State* L, int index, const haylen::nodes::ComponentType& type);

    // Lists every registered type as `{name, phases, properties}`, each property as `{name, kind, unit, saved}`.
    static int types(lua_State* L);

    // The methods `addComponent`, `component`, `components`, `removeComponent`, `saveComponents` and `loadComponents` of the node class of a dimension, whose userdata the first argument holds.
    template <typename NodeType> static int addComponent(lua_State* L) {
        return addTo(L, lua::Userdata::check<NodeType>(L, 1));
    }
    template <typename NodeType> static int component(lua_State* L) {
        return find(L, lua::Userdata::check<NodeType>(L, 1));
    }
    template <typename NodeType> static int components(lua_State* L) {
        return list(L, lua::Userdata::check<NodeType>(L, 1));
    }
    template <typename NodeType> static int removeComponent(lua_State* L) {
        return removeFrom(L, lua::Userdata::check<NodeType>(L, 1));
    }
    template <typename NodeType> static int saveComponents(lua_State* L) {
        return saveOf(L, lua::Userdata::check<NodeType>(L, 1));
    }
    template <typename NodeType> static int loadComponents(lua_State* L) {
        return loadInto(L, lua::Userdata::check<NodeType>(L, 1));
    }

  private:
    [[nodiscard]] static const haylen::core::TypeDescriptor::Property& checkProperty(lua_State* L, const haylen::nodes::ComponentType& type, std::string_view name);
    static int addTo(lua_State* L, const haylen::nodes::Node& node);
    static int find(lua_State* L, const haylen::nodes::Node& node);
    static int list(lua_State* L, const haylen::nodes::Node& node);
    static int removeFrom(lua_State* L, const haylen::nodes::Node& node);
    static int saveOf(lua_State* L, const haylen::nodes::Node& node);
    static int loadInto(lua_State* L, const haylen::nodes::Node& node);
    static int get(lua_State* L);
    static int set(lua_State* L);
    static int save(lua_State* L);
    static int remove(lua_State* L);
    static int type(lua_State* L);
    static int node(lua_State* L);
    static int valid(lua_State* L);

    // The pushers of the nodes of each dimension, by the dimension less two.
    inline static std::array<NodePusher, 2> pushers{};
};

} // namespace haylen::lua::nodes
