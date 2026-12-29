#include "3d/nodes/Nodes3DBinding.hpp"

#include <array>
#include <initializer_list>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "3d/nodes/NodeList3DBinding.hpp"
#include "3d/nodes/Path3DBinding.hpp"
#include "3d/nodes/WorldCells3DBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/nodes/OriginFollow3D.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/SnapshotSubjects.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Vec3.hpp"
#include "nodes/NodeBinding.hpp"

namespace haylen::lua::nodes3d {

using haylen::nodes3d::Inheritance3D;
using haylen::nodes3d::Node3D;
using haylen::nodes3d::NodeProperties3D;
using haylen::nodes3d::NodeTree3D;
using lua::nodes::NodeBinding;

void Nodes3DBinding::emplaceTree(lua_State* L, const std::shared_ptr<haylen::nodes::NodeTree>& tree) {
    lua::Userdata::emplace<NodeTree3D>(L, std::static_pointer_cast<NodeTree3D>(tree));
}

void Nodes3DBinding::emplaceNode(lua_State* L, const haylen::nodes::Node& node) {
    lua::Userdata::emplace<Node3D>(L, Node3D::from(node));
}

void Nodes3DBinding::pushObject(lua_State* L, const void* object) {
    NodeBinding::pushNode(L, *static_cast<const Node3D*>(object));
}

haylen::nodes::Node* Nodes3DBinding::testNode(lua_State* L, int index) {
    return lua::Userdata::test<Node3D>(L, index);
}

haylen::nodes::NodeTree* Nodes3DBinding::testTree(lua_State* L, int index) {
    return lua::Userdata::test<NodeTree3D>(L, index);
}

NodeTree3D& Nodes3DBinding::checkTree(lua_State* L, int index) {
    return lua::Userdata::check<NodeTree3D>(L, index);
}

Node3D& Nodes3DBinding::checkNode(lua_State* L, int index) {
    return lua::Userdata::check<Node3D>(L, index);
}

NodeProperties3D Nodes3DBinding::readProperties(lua_State* L, int index, std::initializer_list<lua::Table::FieldNames> extraFields) {
    std::vector<lua::Table::FieldNames> accepted{kPropertyFields, NodeBinding::kCommonFields};
    accepted.insert(accepted.end(), extraFields.begin(), extraFields.end());
    const lua::Options fields(L, index, accepted);
    NodeProperties3D properties;
    fields.read("name", properties.name);
    fields.read("position", properties.position);
    fields.read("rotation", properties.rotation);
    fields.read("scale", properties.scale);
    fields.read("visible", properties.visible);
    fields.read("enabled", properties.enabled);
    fields.read("layers", properties.layers);
    fields.read("static", properties.isStatic);
    fields.read("frustumCulling", properties.frustumCulling);
    fields.read("renderOrder", properties.renderOrder);
    fields.read("inheritPosition", properties.inheritance.position);
    fields.read("inheritRotation", properties.inheritance.rotation);
    fields.read("inheritScale", properties.inheritance.scale);
    fields.read("interpolate", properties.interpolate);
    fields.read("tags", properties.tags);
    return properties;
}

haylen::nodes::Node Nodes3DBinding::buildNode(lua_State* L, haylen::nodes::NodeTree& tree, const haylen::nodes::Node& parent, int table) {
    auto& tree3d = static_cast<NodeTree3D&>(tree);
    const NodeProperties3D properties = readProperties(L, table, {NodeBinding::kAddedFields});
    return parent.isValid() ? tree3d.add(Node3D::from(parent), properties) : tree3d.add(properties);
}

// Returns the tree of 3D nodes of a world with `tree(world)`, which the world makes the first time it is asked for and whose components run with the frames while the world is not paused.
int Nodes3DBinding::tree(lua_State* L) {
    NodeBinding::pushWorldTree(L, 1, haylen::nodes::Dimension::ThreeD);
    return 1;
}

int Nodes3DBinding::add(lua_State* L) {
    return NodeBinding::add(L, haylen::nodes::Dimension::ThreeD, &buildNode);
}

// Makes a list of nodes of the tree with `newNodeList([nodes])`, filled from an array of its nodes.
int Nodes3DBinding::treeNewNodeList(lua_State* L) {
    static_cast<void>(checkTree(L, 1));
    NodeList3D::push(L, 1, 2);
    return 1;
}

// Moves many nodes from a float buffer with `writeTransforms(nodes, buffer[, first])`, seven floats for each node from the position `first`.
int Nodes3DBinding::treeWriteTransforms(lua_State* L) {
    NodeTree3D& tree = checkTree(L, 1);
    const std::span<const Node3D> nodes = NodeList3D::read(L, 2, 1, "This list of nodes belongs to another 3D node tree.");
    const std::span<float> values = lua::Userdata::check<haylen::core::FloatBuffer>(L, 3).getValues();
    const lua_Integer first = luaL_optinteger(L, 4, 1);
    luaL_argcheck(L, first >= 1 && static_cast<std::size_t>(first) <= values.size() + 1, 4, "the first position is outside the buffer");
    tree.writeTransforms(nodes, values.subspan(static_cast<std::size_t>(first - 1)));
    return 0;
}

int Nodes3DBinding::treeReadWorldTransforms(lua_State* L) {
    NodeTree3D& tree = checkTree(L, 1);
    const std::span<const Node3D> nodes = NodeList3D::read(L, 2, 1, "This list of nodes belongs to another 3D node tree.");
    const std::span<float> values = lua::Userdata::check<haylen::core::FloatBuffer>(L, 3).getValues();
    const lua_Integer first = luaL_optinteger(L, 4, 1);
    luaL_argcheck(L, first >= 1 && static_cast<std::size_t>(first) <= values.size() + 1, 4, "the first position is outside the buffer");
    tree.readWorldTransforms(nodes, values.subspan(static_cast<std::size_t>(first - 1)));
    return 0;
}

// Keeps the origin near a node with `followOrigin(node[, {distance = 1024, step = 64}])`, or leaves it where it is with `followOrigin(nil)`.
int Nodes3DBinding::treeFollowOrigin(lua_State* L) {
    NodeTree3D& tree = checkTree(L, 1);
    luaL_checkany(L, 2);
    if (lua_isnil(L, 2)) {
        tree.stopFollowingOrigin();
        return 0;
    }

    haylen::nodes3d::OriginFollow3D follow;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kFollowFields})) {
        fields->read("distance", follow.distance);
        fields->read("step", follow.step);
    }

    tree.followOrigin(checkNode(L, 2), follow);
    return 0;
}

template <bool Inheritance3D::* Part> int Nodes3DBinding::nodeGetInherit(lua_State* L) {
    lua::Stack::push(L, checkNode(L, 1).getInheritance().*Part);
    return 1;
}

template <bool Inheritance3D::* Part> int Nodes3DBinding::nodeSetInherit(lua_State* L) {
    Node3D& node = checkNode(L, 1);
    Inheritance3D inheritance = node.getInheritance();
    inheritance.*Part = lua::Stack::read<bool>(L, 3);
    node.setInheritance(inheritance);
    return 0;
}

int Nodes3DBinding::nodeLookAt(lua_State* L) {
    Node3D& node = checkNode(L, 1);
    const haylen::math::Vec3 target = lua::Stack::read<haylen::math::Vec3>(L, 2);
    const haylen::math::Vec3 up = lua_isnoneornil(L, 3) ? haylen::math::Vec3::up() : lua::Stack::read<haylen::math::Vec3>(L, 3);
    node.lookAt(target, up);
    return 0;
}

int Nodes3DBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newWorldCells", &lua::Binding::native<&WorldCells3DBinding::create>},
        {"path", &lua::Binding::native<&Path3DBinding::createPath>},
        {"pathFollower", &lua::Binding::native<&Path3DBinding::createFollower>},
        {"tree", &lua::Binding::native<&tree>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

void Nodes3DBinding::install(lua_State* L) {
    NodeBinding::install(L, haylen::nodes::Dimension::ThreeD, {.emplaceTree = &emplaceTree, .emplaceNode = &emplaceNode, .testNode = &testNode, .testTree = &testTree});

    lua::ClassBuilder<NodeTree3D> trees(L);
    NodeBinding::addTreeMembers(trees);
    trees.function("add", &lua::Binding::native<&add>).function("newNodeList", &lua::Binding::native<&treeNewNodeList>).function("writeTransforms", &lua::Binding::native<&treeWriteTransforms>).function("readWorldTransforms", &lua::Binding::native<&treeReadWorldTransforms>);
    trees.property("origin", &lua::Binding::method<&NodeTree3D::getOrigin>).function("toGlobal", &lua::Binding::method<&NodeTree3D::toGlobal>).function("toLocal", &lua::Binding::method<&NodeTree3D::toLocal>).function("shiftOrigin", &lua::Binding::method<&NodeTree3D::shiftOrigin>).function("followOrigin", &lua::Binding::native<&treeFollowOrigin>).install();
    NodeList3D::install(L);
    WorldCells3DBinding::install(L);
    Path3DBinding::install(L);

    lua::ClassBuilder<Node3D> nodes(L);
    NodeBinding::addNodeMembers(nodes);
    nodes.liveAccessor<&Node3D::getPosition, &Node3D::setPosition>("position").liveAccessor<&Node3D::getX, &Node3D::setX>("x").liveAccessor<&Node3D::getY, &Node3D::setY>("y").liveAccessor<&Node3D::getZ, &Node3D::setZ>("z").liveAccessor<&Node3D::getRotation, &Node3D::setRotation>("rotation").liveAccessor<&Node3D::getScale, &Node3D::setScale>("scale").accessor<&Node3D::getTransform, &Node3D::setTransform>("transform").accessor<&Node3D::isVisible, &Node3D::setVisible>("visible").accessor<&Node3D::getLayers, &Node3D::setLayers>("layers").accessor<&Node3D::isStatic, &Node3D::setStatic>("static").accessor<&Node3D::hasFrustumCulling, &Node3D::setFrustumCulling>("frustumCulling").accessor<&Node3D::getRenderOrder, &Node3D::setRenderOrder>("renderOrder").property("inheritPosition", &lua::Binding::native<&nodeGetInherit<&Inheritance3D::position>>, &lua::Binding::native<&nodeSetInherit<&Inheritance3D::position>>).property("inheritRotation", &lua::Binding::native<&nodeGetInherit<&Inheritance3D::rotation>>, &lua::Binding::native<&nodeSetInherit<&Inheritance3D::rotation>>).property("inheritScale", &lua::Binding::native<&nodeGetInherit<&Inheritance3D::scale>>, &lua::Binding::native<&nodeSetInherit<&Inheritance3D::scale>>).property("worldMatrix", &lua::Binding::method<&Node3D::getWorldMatrix>).liveAccessor<&Node3D::getWorldPosition, &Node3D::setWorldPosition>("worldPosition").liveAccessor<&Node3D::getWorldRotation, &Node3D::setWorldRotation>("worldRotation").property("worldScale", &lua::Binding::method<&Node3D::getWorldScale>).property("worldVisible", &lua::Binding::method<&Node3D::isWorldVisible>).accessor<&Node3D::isInterpolating, &Node3D::setInterpolating>("interpolate").function("resetInterpolation", &lua::Binding::method<&Node3D::resetInterpolation>).function("add", &lua::Binding::native<&add>).function("toWorld", &lua::Binding::method<&Node3D::toWorld>).function("toLocal", &lua::Binding::method<&Node3D::toLocal>).function("lookAt", &lua::Binding::native<&nodeLookAt>).install();

    lua::RegisteredObjects::add<Node3D, &pushObject>(L);
    lua::SnapshotSubjects::add<NodeTree3D>(L, &NodeBinding::makeSnapshotPart);
    lua::Binding::preload(L, "haylen.nodes3d", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::nodes3d
