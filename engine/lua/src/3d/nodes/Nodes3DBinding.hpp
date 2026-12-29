#pragma once

#include <array>
#include <initializer_list>
#include <memory>
#include <string_view>

#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeProperties3D.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/nodes/Node.hpp"
#include "haylen/nodes/NodeTree.hpp"

struct lua_State;

namespace haylen::nodes3d {
class NodeTree3D;
}

namespace haylen::lua {

template <> struct Type<haylen::nodes3d::NodeTree3D> {
    static constexpr const char* kName = "haylen.NodeTree3D";
    using Storage = std::shared_ptr<haylen::nodes3d::NodeTree3D>;
};

// A node keeps the userdata of its tree as its user value, where the tree keeps the data tables of its nodes.
template <> struct Type<haylen::nodes3d::Node3D> {
    static constexpr const char* kName = "haylen.Node3D";
    using Storage = haylen::nodes3d::Node3D;
};

} // namespace haylen::lua

namespace haylen::lua::nodes3d {

// Installs `haylen.nodes3d` with the `NodeTree3D` and `Node3D` classes, which take the members of every tree and node from `lua::nodes::NodeBinding`.
class Nodes3DBinding final {
  public:
    static void install(lua_State* L);

    // Reads the properties of a 3D node from the table at the index, which holds the keys of the properties and the keys that the caller names besides them, and nothing else.
    [[nodiscard]] static haylen::nodes3d::NodeProperties3D readProperties(lua_State* L, int index, std::initializer_list<lua::Table::FieldNames> extraFields);

  private:
    static constexpr std::array<std::string_view, 12> kPropertyFields{"position", "rotation", "scale", "visible", "layers", "static", "frustumCulling", "renderOrder", "inheritPosition", "inheritRotation", "inheritScale", "interpolate"};

    static constexpr std::array<std::string_view, 2> kFollowFields{"distance", "step"};

    static void emplaceTree(lua_State* L, const std::shared_ptr<haylen::nodes::NodeTree>& tree);
    static void emplaceNode(lua_State* L, const haylen::nodes::Node& node);
    static void pushObject(lua_State* L, const void* object);
    [[nodiscard]] static haylen::nodes::Node* testNode(lua_State* L, int index);
    [[nodiscard]] static haylen::nodes::NodeTree* testTree(lua_State* L, int index);
    [[nodiscard]] static haylen::nodes3d::NodeTree3D& checkTree(lua_State* L, int index);
    [[nodiscard]] static haylen::nodes3d::Node3D& checkNode(lua_State* L, int index);

    [[nodiscard]] static haylen::nodes::Node buildNode(lua_State* L, haylen::nodes::NodeTree& tree, const haylen::nodes::Node& parent, int table);

    static int tree(lua_State* L);

    static int add(lua_State* L);
    static int treeNewNodeList(lua_State* L);
    static int treeWriteTransforms(lua_State* L);
    static int treeReadWorldTransforms(lua_State* L);
    static int treeFollowOrigin(lua_State* L);

    template <bool haylen::nodes3d::Inheritance3D::* Part> static int nodeGetInherit(lua_State* L);
    template <bool haylen::nodes3d::Inheritance3D::* Part> static int nodeSetInherit(lua_State* L);
    static int nodeLookAt(lua_State* L);

    static int open(lua_State* L);
};

} // namespace haylen::lua::nodes3d
