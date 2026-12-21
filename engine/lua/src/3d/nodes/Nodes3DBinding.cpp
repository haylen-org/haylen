#include "3d/nodes/Nodes3DBinding.hpp"

#include <span>
#include <utility>
#include <vector>

#include "core/FloatBufferBinding.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "nodes/NodeBinding.hpp"

namespace haylen::lua::nodes3d {

using haylen::nodes3d::Inheritance3D;
using haylen::nodes3d::Node3D;
using haylen::nodes3d::NodeProperties3D;
using haylen::nodes3d::NodeTree3D;
using lua::nodes::NodeBinding;

void Nodes3DBinding::emplaceNode(lua_State* L, const haylen::nodes::Node& node) {
    lua::Userdata::emplace<Node3D>(L, Node3D::from(node));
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

NodeProperties3D Nodes3DBinding::readProperties(lua_State* L, int index) {
    lua::Table::checkFields(L, index, {kPropertyFields, NodeBinding::kCommonFields, NodeBinding::kAddedFields});
    NodeProperties3D properties;
    lua::Table::readField(L, index, "name", properties.name);
    lua::Table::readField(L, index, "position", properties.position);
    lua::Table::readField(L, index, "rotation", properties.rotation);
    lua::Table::readField(L, index, "scale", properties.scale);
    lua::Table::readField(L, index, "visible", properties.visible);
    lua::Table::readField(L, index, "enabled", properties.enabled);
    lua::Table::readField(L, index, "layers", properties.layers);
    lua::Table::readField(L, index, "static", properties.isStatic);
    lua::Table::readField(L, index, "frustumCulling", properties.frustumCulling);
    lua::Table::readField(L, index, "renderOrder", properties.renderOrder);
    lua::Table::readField(L, index, "inheritPosition", properties.inheritance.position);
    lua::Table::readField(L, index, "inheritRotation", properties.inheritance.rotation);
    lua::Table::readField(L, index, "inheritScale", properties.inheritance.scale);
    lua::Table::readField(L, index, "tags", properties.tags);
    return properties;
}

haylen::nodes::Node Nodes3DBinding::buildNode(lua_State* L, haylen::nodes::NodeTree& tree, const haylen::nodes::Node& parent, int table) {
    auto& tree3d = static_cast<NodeTree3D&>(tree);
    const NodeProperties3D properties = readProperties(L, table);
    return parent.isValid() ? tree3d.add(Node3D::from(parent), properties) : tree3d.add(properties);
}

// The trees of the state are trees of the nodes plugin, whose components run with the frames.
int Nodes3DBinding::newTree(lua_State* L) {
    std::shared_ptr<NodeTree3D> tree = lua::Runtime::getEngine(L).getService<haylen::nodes::NodesPlugin>().createTree<NodeTree3D>();
    NodeTree3D& created = *tree;
    lua::Userdata::emplace<NodeTree3D>(L, std::move(tree));
    NodeBinding::addTree(L, created);
    return 1;
}

int Nodes3DBinding::add(lua_State* L) {
    return NodeBinding::add(L, haylen::nodes::Dimension::ThreeD, &buildNode);
}

// Moves many nodes from a float buffer with `writeTransforms(nodes, buffer[, first])`, seven floats for each node from the position `first`.
int Nodes3DBinding::treeWriteTransforms(lua_State* L) {
    NodeTree3D& tree = checkTree(L, 1);
    const std::vector<Node3D> nodes = NodeBinding::readNodes<Node3D>(L, 2);
    const std::span<float> values = lua::Userdata::check<haylen::core::FloatBuffer>(L, 3).getValues();
    const lua_Integer first = luaL_optinteger(L, 4, 1);
    luaL_argcheck(L, first >= 1 && static_cast<std::size_t>(first) <= values.size() + 1, 4, "the first position is outside the buffer");
    tree.writeTransforms(nodes, values.subspan(static_cast<std::size_t>(first - 1)));
    return 0;
}

int Nodes3DBinding::treeReadTransforms(lua_State* L) {
    NodeTree3D& tree = checkTree(L, 1);
    const std::vector<Node3D> nodes = NodeBinding::readNodes<Node3D>(L, 2);
    const std::span<float> values = lua::Userdata::check<haylen::core::FloatBuffer>(L, 3).getValues();
    const lua_Integer first = luaL_optinteger(L, 4, 1);
    luaL_argcheck(L, first >= 1 && static_cast<std::size_t>(first) <= values.size() + 1, 4, "the first position is outside the buffer");
    tree.readTransforms(nodes, values.subspan(static_cast<std::size_t>(first - 1)));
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
    const luaL_Reg functions[] = {
        {"newTree", &lua::Binding::native<&newTree>},
        {nullptr, nullptr},
    };
    lua::Binding::newModule(L, functions);
    return 1;
}

void Nodes3DBinding::install(lua_State* L) {
    NodeBinding::install(L, haylen::nodes::Dimension::ThreeD, {.emplaceNode = &emplaceNode, .testNode = &testNode, .testTree = &testTree});

    lua::ClassBuilder<NodeTree3D> trees(L);
    NodeBinding::addTreeMembers(trees);
    trees.function("add", &lua::Binding::native<&add>).function("writeTransforms", &lua::Binding::native<&treeWriteTransforms>).function("readTransforms", &lua::Binding::native<&treeReadTransforms>).install();

    lua::ClassBuilder<Node3D> nodes(L);
    NodeBinding::addNodeMembers(nodes);
    nodes.liveAccessor<&Node3D::getPosition, &Node3D::setPosition>("position").liveAccessor<&Node3D::getX, &Node3D::setX>("x").liveAccessor<&Node3D::getY, &Node3D::setY>("y").liveAccessor<&Node3D::getZ, &Node3D::setZ>("z").liveAccessor<&Node3D::getRotation, &Node3D::setRotation>("rotation").liveAccessor<&Node3D::getScale, &Node3D::setScale>("scale").accessor<&Node3D::getTransform, &Node3D::setTransform>("transform").accessor<&Node3D::isVisible, &Node3D::setVisible>("visible").accessor<&Node3D::getLayers, &Node3D::setLayers>("layers").accessor<&Node3D::isStatic, &Node3D::setStatic>("static").accessor<&Node3D::hasFrustumCulling, &Node3D::setFrustumCulling>("frustumCulling").accessor<&Node3D::getRenderOrder, &Node3D::setRenderOrder>("renderOrder").property("inheritPosition", &lua::Binding::native<&nodeGetInherit<&Inheritance3D::position>>, &lua::Binding::native<&nodeSetInherit<&Inheritance3D::position>>).property("inheritRotation", &lua::Binding::native<&nodeGetInherit<&Inheritance3D::rotation>>, &lua::Binding::native<&nodeSetInherit<&Inheritance3D::rotation>>).property("inheritScale", &lua::Binding::native<&nodeGetInherit<&Inheritance3D::scale>>, &lua::Binding::native<&nodeSetInherit<&Inheritance3D::scale>>).property("worldMatrix", &lua::Binding::method<&Node3D::getWorldMatrix>).liveAccessor<&Node3D::getWorldPosition, &Node3D::setWorldPosition>("worldPosition").liveAccessor<&Node3D::getWorldRotation, &Node3D::setWorldRotation>("worldRotation").property("worldScale", &lua::Binding::method<&Node3D::getWorldScale>).property("worldVisible", &lua::Binding::method<&Node3D::isWorldVisible>).function("add", &lua::Binding::native<&add>).function("toWorld", &lua::Binding::method<&Node3D::toWorld>).function("toLocal", &lua::Binding::method<&Node3D::toLocal>).function("lookAt", &lua::Binding::native<&nodeLookAt>).install();

    lua::Binding::preload(L, "haylen.nodes3d", &open);
}

} // namespace haylen::lua::nodes3d
