#include "3d/graphics/NodePicks3DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <vector>

#include "3d/graphics/Camera3DBinding.hpp"
#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "3d/nodes/Nodes3DBinding.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassExtension.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "nodes/NodeBinding.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::Camera3D;
using haylen::graphics3d::Graphics3DPlugin;

haylen::math::Rect2D NodePicks3DBinding::readDestination(lua_State* L, const std::optional<lua::Options>& fields) {
    if (!fields || !fields->push("destination")) {
        return lua::Runtime::getEngine(L).getService<haylen::graphics::Viewport>().getVisibleRect();
    }

    const auto destination = lua::Stack::read<haylen::math::Rect2D>(L, -1);
    lua_pop(L, 1);
    return destination;
}

Graphics3DPlugin::PickOptions NodePicks3DBinding::readReach(const std::optional<lua::Options>& fields) {
    Graphics3DPlugin::PickOptions options;
    if (fields) {
        fields->read("layers", options.layers);
        fields->read("hidden", options.hidden);
    }

    return options;
}

int NodePicks3DBinding::pushNodeHit(lua_State* L, const std::optional<Graphics3DPlugin::NodeHit>& found) {
    if (!found) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 10);
    lua::nodes::NodeBinding::pushNode(L, found->node);
    lua_setfield(L, -2, "node");
    RenderWorld3DBinding::setHit(L, found->hit);
    return 1;
}

// Returns the node of the tree that a ray of the world meets first with `tree:raycast(ray[, {layers, hidden, camera, viewSize, threshold, screenThreshold}])`, or nil.
int NodePicks3DBinding::raycast(lua_State* L) {
    const haylen::nodes3d::NodeTree3D& tree = lua::Userdata::check<haylen::nodes3d::NodeTree3D>(L, 1);
    const auto ray = lua::Stack::read<haylen::math::Ray3D>(L, 2);
    return pushNodeHit(L, lua::Runtime::getEngine(L).getService<Graphics3DPlugin>().raycast(tree, ray, RenderWorld3DBinding::readRaycastOptions(L, 3)));
}

// Returns the node of the tree that the person sees at a point through a camera with `tree:pick(camera, x, y[, {layers, hidden, destination, throughUi, threshold, screenThreshold}])`, or nil.
int NodePicks3DBinding::pick(lua_State* L) {
    const haylen::nodes3d::NodeTree3D& tree = lua::Userdata::check<haylen::nodes3d::NodeTree3D>(L, 1);
    const auto& camera = lua::Userdata::check<Camera3D>(L, 2);
    const haylen::math::Vec2 point{lua::Stack::read<float>(L, 3), lua::Stack::read<float>(L, 4)};
    const std::optional<lua::Options> fields = lua::Options::find(L, 5, {kPickFields});
    const haylen::math::Rect2D destination = readDestination(L, fields);
    Graphics3DPlugin::PickOptions options = readReach(fields);
    if (fields) {
        fields->read("throughUi", options.throughUi);
        fields->read("threshold", options.threshold);
        fields->read("screenThreshold", options.screenThreshold);
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    return pushNodeHit(L, engine.getService<Graphics3DPlugin>().pick(engine, tree, camera, point, destination, options));
}

// Returns the nodes of the tree that a rectangle reaches through a camera with `tree:pickRect(camera, rect[, {layers, hidden, destination, whole}])`. A rectangle that a person drags to the left or up has a width or a height below 0, which names the same rectangle.
int NodePicks3DBinding::pickRect(lua_State* L) {
    const haylen::nodes3d::NodeTree3D& tree = lua::Userdata::check<haylen::nodes3d::NodeTree3D>(L, 1);
    const auto& camera = lua::Userdata::check<Camera3D>(L, 2);
    const auto dragged = lua::Stack::read<haylen::math::Rect2D>(L, 3);
    const haylen::math::Vec2 from{dragged.x, dragged.y};
    const haylen::math::Vec2 to = from + dragged.getSize();
    const haylen::math::Rect2D rect = haylen::math::Rect2D::fromMinMax(haylen::math::Vec2::min(from, to), haylen::math::Vec2::max(from, to));
    const std::optional<lua::Options> fields = lua::Options::find(L, 4, {kRectFields});
    const haylen::math::Rect2D destination = readDestination(L, fields);
    bool whole = false;
    if (fields) {
        fields->read("whole", whole);
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const std::vector<haylen::nodes3d::Node3D> nodes = engine.getService<Graphics3DPlugin>().pickRect(engine, tree, camera, rect, destination, readReach(fields), whole);
    lua_createtable(L, static_cast<int>(nodes.size()), 0);
    for (std::size_t index = 0; index < nodes.size(); ++index) {
        lua::nodes::NodeBinding::pushNode(L, nodes[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// The 3D graphics also run in an app that leaves out the nodes, whose scripts hold no tree.
void NodePicks3DBinding::install(lua_State* L) {
    if (!lua::Runtime::getEngine(L).getService<lua::ScriptPlugin>().holdsPlugin("haylen.nodes")) {
        return;
    }

    lua::ClassExtension<haylen::nodes3d::NodeTree3D>(L).function("raycast", &lua::Binding::native<&raycast>).function("pick", &lua::Binding::native<&pick>).function("pickRect", &lua::Binding::native<&pickRect>);
}

} // namespace haylen::lua::graphics3d
