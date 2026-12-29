#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/nodes/NodeProperties2D.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/nodes/Node.hpp"
#include "haylen/nodes/NodeTree.hpp"

struct lua_State;

namespace haylen::nodes2d {
class NodeTree2D;
}

namespace haylen::lua {

template <> struct Type<haylen::nodes2d::NodeTree2D> {
    static constexpr const char* kName = "haylen.NodeTree2D";
    using Storage = std::shared_ptr<haylen::nodes2d::NodeTree2D>;
};

// A node keeps the userdata of its tree as its user value, where the tree keeps the data tables of its nodes.
template <> struct Type<haylen::nodes2d::Node2D> {
    static constexpr const char* kName = "haylen.Node2D";
    using Storage = haylen::nodes2d::Node2D;
};

} // namespace haylen::lua

namespace haylen::lua::nodes2d {

// Installs `haylen.nodes2d` with the `NodeTree2D` and `Node2D` classes, which take the members of every tree and node from `lua::nodes::NodeBinding`.
class Nodes2DBinding final {
  public:
    static void install(lua_State* L);

    // Returns the `NodeTree2D` at index, for the modules whose functions take a tree, and raises an argument error for any other value.
    [[nodiscard]] static haylen::nodes2d::NodeTree2D& checkTree(lua_State* L, int index);

  private:
    static constexpr std::array<std::string_view, 11> kPropertyFields{"x", "y", "rotation", "scaleX", "scaleY", "color", "visible", "layer", "depth", "sortOffset", "interpolate"};

    static void emplaceTree(lua_State* L, const std::shared_ptr<haylen::nodes::NodeTree>& tree);
    static void emplaceNode(lua_State* L, const haylen::nodes::Node& node);
    static void pushObject(lua_State* L, const void* object);
    [[nodiscard]] static haylen::nodes::Node* testNode(lua_State* L, int index);
    [[nodiscard]] static haylen::nodes::NodeTree* testTree(lua_State* L, int index);

    [[nodiscard]] static haylen::nodes2d::NodeProperties2D readProperties(lua_State* L, int index);
    [[nodiscard]] static haylen::nodes::Node buildNode(lua_State* L, haylen::nodes::NodeTree& tree, const haylen::nodes::Node& parent, int table);

    static int tree(lua_State* L);

    static int add(lua_State* L);
    static int treeDraw(lua_State* L);
    static int treeNewNodeList(lua_State* L);
    static int treeWriteTransforms(lua_State* L);
    static int treeReadWorldTransforms(lua_State* L);

    // Turns a tree and the key of one of its nodes into the node, for the selection of the inspector.
    static int pickNode(lua_State* L);

    static int open(lua_State* L);
};

} // namespace haylen::lua::nodes2d
