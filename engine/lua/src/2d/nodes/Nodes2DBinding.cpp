#include "2d/nodes/Nodes2DBinding.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <utility>

#include "2d/nodes/NodeList2DBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "debug/PickRegistry.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/SnapshotSubjects.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "nodes/NodeBinding.hpp"

namespace haylen::lua::nodes2d {

using haylen::nodes2d::Node2D;
using haylen::nodes2d::NodeProperties2D;
using haylen::nodes2d::NodeTree2D;
using lua::nodes::NodeBinding;

void Nodes2DBinding::emplaceTree(lua_State* L, const std::shared_ptr<haylen::nodes::NodeTree>& tree) {
    lua::Userdata::emplace<NodeTree2D>(L, std::static_pointer_cast<NodeTree2D>(tree));
}

void Nodes2DBinding::emplaceNode(lua_State* L, const haylen::nodes::Node& node) {
    lua::Userdata::emplace<Node2D>(L, Node2D::from(node));
}

void Nodes2DBinding::pushObject(lua_State* L, const void* object) {
    NodeBinding::pushNode(L, *static_cast<const Node2D*>(object));
}

haylen::nodes::Node* Nodes2DBinding::testNode(lua_State* L, int index) {
    return lua::Userdata::test<Node2D>(L, index);
}

haylen::nodes::NodeTree* Nodes2DBinding::testTree(lua_State* L, int index) {
    return lua::Userdata::test<NodeTree2D>(L, index);
}

NodeTree2D& Nodes2DBinding::checkTree(lua_State* L, int index) {
    return lua::Userdata::check<NodeTree2D>(L, index);
}

NodeProperties2D Nodes2DBinding::readProperties(lua_State* L, int index) {
    const lua::Options fields(L, index, {kPropertyFields, NodeBinding::kCommonFields, NodeBinding::kAddedFields});
    NodeProperties2D properties;
    fields.read("name", properties.name);
    fields.read("x", properties.position.x);
    fields.read("y", properties.position.y);
    fields.read("rotation", properties.rotation);
    fields.read("scaleX", properties.scale.x);
    fields.read("scaleY", properties.scale.y);
    fields.read("color", properties.color);
    fields.read("visible", properties.visible);
    fields.read("enabled", properties.enabled);
    fields.read("layer", properties.layer);
    fields.read("depth", properties.depth);
    fields.read("sortOffset", properties.sortOffset);
    fields.read("interpolate", properties.interpolate);
    fields.read("tags", properties.tags);
    return properties;
}

haylen::nodes::Node Nodes2DBinding::buildNode(lua_State* L, haylen::nodes::NodeTree& tree, const haylen::nodes::Node& parent, int table) {
    auto& tree2d = static_cast<NodeTree2D&>(tree);
    const NodeProperties2D properties = readProperties(L, table);
    return parent.isValid() ? tree2d.add(Node2D::from(parent), properties) : tree2d.add(properties);
}

// Returns the tree of 2D nodes of a world with `tree(world)`, which the world makes the first time it is asked for and whose components run with the frames while the world is not paused.
int Nodes2DBinding::tree(lua_State* L) {
    NodeBinding::pushWorldTree(L, 1, haylen::nodes::Dimension::TwoD);
    return 1;
}

int Nodes2DBinding::add(lua_State* L) {
    return NodeBinding::add(L, haylen::nodes::Dimension::TwoD, &buildNode);
}

// Draws into the open canvas and returns how many components it drew and left out. While a pick looks for its hit, the tree tells the inspector which Lua value its tags name.
int Nodes2DBinding::treeDraw(lua_State* L) {
    NodeTree2D& tree = checkTree(L, 1);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    haylen::graphics2d::Graphics2DPlugin& graphics = engine.getService<haylen::graphics2d::Graphics2DPlugin>();
    if (engine.getService<haylen::graphics2d::Renderer2D>().isPickSearching()) {
        lua::debug::PickRegistry::remember(L, 1, haylen::debug::Picking::ownerOf(&tree), &lua::Binding::native<&pickNode>);
    }

    const haylen::graphics2d::NodeDrawer2D::Result result = graphics.drawTree(tree);
    lua::Stack::push(L, result.drawn);
    lua::Stack::push(L, result.culled);
    return 2;
}

int Nodes2DBinding::pickNode(lua_State* L) {
    NodeBinding::pushNode(L, checkTree(L, 1).findByKey(static_cast<std::uint64_t>(lua_tointeger(L, 2))));
    return 1;
}

// Makes a list of nodes of the tree with `newNodeList([nodes])`, filled from an array of its nodes.
int Nodes2DBinding::treeNewNodeList(lua_State* L) {
    static_cast<void>(checkTree(L, 1));
    NodeList2D::push(L, 1, 2);
    return 1;
}

// Moves many nodes from a float buffer with `writeTransforms(nodes, buffer[, first])`, three floats for each node from the position `first`: `x`, `y` and the rotation.
int Nodes2DBinding::treeWriteTransforms(lua_State* L) {
    NodeTree2D& tree = checkTree(L, 1);
    const std::span<const Node2D> nodes = NodeList2D::read(L, 2, 1, "This list of nodes belongs to another 2D node tree.");
    const std::span<float> values = lua::Userdata::check<haylen::core::FloatBuffer>(L, 3).getValues();
    const lua_Integer first = luaL_optinteger(L, 4, 1);
    luaL_argcheck(L, first >= 1 && static_cast<std::size_t>(first) <= values.size() + 1, 4, "the first position is outside the buffer");
    tree.writeTransforms(nodes, values.subspan(static_cast<std::size_t>(first - 1)));
    return 0;
}

int Nodes2DBinding::treeReadWorldTransforms(lua_State* L) {
    NodeTree2D& tree = checkTree(L, 1);
    const std::span<const Node2D> nodes = NodeList2D::read(L, 2, 1, "This list of nodes belongs to another 2D node tree.");
    const std::span<float> values = lua::Userdata::check<haylen::core::FloatBuffer>(L, 3).getValues();
    const lua_Integer first = luaL_optinteger(L, 4, 1);
    luaL_argcheck(L, first >= 1 && static_cast<std::size_t>(first) <= values.size() + 1, 4, "the first position is outside the buffer");
    tree.readWorldTransforms(nodes, values.subspan(static_cast<std::size_t>(first - 1)));
    return 0;
}

int Nodes2DBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"tree", &lua::Binding::native<&tree>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

void Nodes2DBinding::install(lua_State* L) {
    NodeBinding::install(L, haylen::nodes::Dimension::TwoD, {.emplaceTree = &emplaceTree, .emplaceNode = &emplaceNode, .testNode = &testNode, .testTree = &testTree});

    lua::ClassBuilder<NodeTree2D> trees(L);
    NodeBinding::addTreeMembers(trees);
    trees.function("add", &lua::Binding::native<&add>).function("draw", &lua::Binding::native<&treeDraw>).function("newNodeList", &lua::Binding::native<&treeNewNodeList>).function("writeTransforms", &lua::Binding::native<&treeWriteTransforms>).function("readWorldTransforms", &lua::Binding::native<&treeReadWorldTransforms>).install();
    NodeList2D::install(L);

    lua::ClassBuilder<Node2D> nodes(L);
    NodeBinding::addNodeMembers(nodes);
    nodes.liveAccessor<&Node2D::getPosition, &Node2D::setPosition>("position").liveAccessor<&Node2D::getX, &Node2D::setX>("x").liveAccessor<&Node2D::getY, &Node2D::setY>("y").liveAccessor<&Node2D::getRotation, &Node2D::setRotation>("rotation").liveAccessor<&Node2D::getScale, &Node2D::setScale>("scale").liveAccessor<&Node2D::getScaleX, &Node2D::setScaleX>("scaleX").liveAccessor<&Node2D::getScaleY, &Node2D::setScaleY>("scaleY").liveAccessor<&Node2D::getColor, &Node2D::setColor>("color").accessor<&Node2D::isVisible, &Node2D::setVisible>("visible").accessor<&Node2D::getLayer, &Node2D::setLayer>("layer").liveAccessor<&Node2D::getDepth, &Node2D::setDepth>("depth").accessor<&Node2D::getSortOffset, &Node2D::setSortOffset>("sortOffset").property("worldTransform", &lua::Binding::method<&Node2D::getWorldTransform>).liveAccessor<&Node2D::getWorldPosition, &Node2D::setWorldPosition>("worldPosition").liveAccessor<&Node2D::getWorldRotation, &Node2D::setWorldRotation>("worldRotation").property("worldScale", &lua::Binding::method<&Node2D::getWorldScale>).property("worldColor", &lua::Binding::method<&Node2D::getWorldColor>).property("worldLayer", &lua::Binding::method<&Node2D::getWorldLayer>).property("worldVisible", &lua::Binding::method<&Node2D::isWorldVisible>).accessor<&Node2D::isInterpolating, &Node2D::setInterpolating>("interpolate").function("resetInterpolation", &lua::Binding::method<&Node2D::resetInterpolation>).function("add", &lua::Binding::native<&add>).function("toWorld", &lua::Binding::method<&Node2D::toWorld>).function("toLocal", &lua::Binding::method<&Node2D::toLocal>).install();

    lua::RegisteredObjects::add<Node2D, &pushObject>(L);
    lua::SnapshotSubjects::add<NodeTree2D>(L, &NodeBinding::makeSnapshotPart);
    lua::Binding::preload(L, "haylen.nodes2d", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::nodes2d
