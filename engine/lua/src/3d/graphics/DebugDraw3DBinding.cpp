#include "3d/graphics/DebugDraw3DBinding.hpp"

#include <lua.hpp>

#include <format>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "3d/animation/Clip3DBinding.hpp"
#include "3d/animation/Skeleton3DBinding.hpp"
#include "3d/graphics/Camera3DBinding.hpp"
#include "3d/graphics/Mesh3DBinding.hpp"
#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "3d/nodes/Nodes3DBinding.hpp"
#include "3d/spatial/MeshBvh3DBinding.hpp"
#include "3d/spatial/ScriptedIndex3D.hpp"
#include "3d/spatial/ScriptedMeshBvh3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::DebugDraw3D;
using haylen::graphics3d::DebugShapes3D;
using haylen::graphics3d::LightInstance3D;
using haylen::graphics3d::Mesh3D;
using haylen::graphics3d::MeshInstance3D;

// Each drawer keeps one object of its drawing, which reaches the drawing of the view that the drawer fills only during the call, so a drawer allocates nothing in a frame. The function leaves with its owner.
haylen::graphics3d::Renderer3D::DebugDrawer DebugDraw3DBinding::makeDrawer(lua_State* L, int function, int owner) {
    auto callback = std::make_shared<lua::Owners::Function>(L, function, owner);
    lua::Userdata::emplace<Target>(L);
    auto object = std::make_shared<lua::Reference>(L, -1);
    lua_pop(L, 1);
    lua_State* main = lua::Runtime::getMainThread(L);
    // clang-format off
    return [callback, object, main](DebugDraw3D& draw) {
        if (!callback->push(main)) {
            return;
        }

        object->push(main);
        Target& target = lua::Userdata::check<Target>(main, -1);
        target.draw = &draw;
        try {
            lua::Runtime::protectedCall(main, 1, 0);
        } catch (...) {
            target.draw = nullptr;
            throw;
        }

        target.draw = nullptr;
    };
    // clang-format on
}

void DebugDraw3DBinding::push(lua_State* L, haylen::graphics3d::Renderer3D& renderer) {
    lua::Userdata::emplace<Target>(L, Target{.draw = &renderer.getDebugDraw(), .kept = true});
}

DebugDraw3DBinding::Target& DebugDraw3DBinding::check(lua_State* L) {
    Target& target = lua::Userdata::check<Target>(L, 1);
    if (target.draw == nullptr) {
        throw std::runtime_error("The debug drawing of a view draws only during the call of its drawer. Draw in the function that \"graphics3d.addDebugDrawer\" calls, or into \"graphics3d.debugDraw\" anywhere else.");
    }

    return target;
}

// The options give the thickness in points of the screen, which starts at 2, whether surfaces hide the lines, which starts on, and the seconds that the lines stay.
DebugDraw3D::Style DebugDraw3DBinding::readStyle(const Target& target, const std::optional<lua::Options>& options) {
    DebugDraw3D::Style style;
    if (options) {
        options->read("thickness", style.thickness);
        options->read("depthTest", style.depthTest);
        style.duration = readDuration(target, options);
    }

    if (!(style.thickness > 0.0F)) {
        throw std::runtime_error("The option \"thickness\" of a debug drawing of 3D must be a number of points above 0.");
    }

    return style;
}

DebugDraw3D::Style DebugDraw3DBinding::readStyle(lua_State* L, const Target& target, int index) {
    return readStyle(target, lua::Options::find(L, index, {kStyleFields}));
}

float DebugDraw3DBinding::readDuration(const Target& target, const std::optional<lua::Options>& options) {
    std::optional<float> duration;
    if (options) {
        options->read("duration", duration);
    }

    if (duration && !target.kept) {
        throw std::runtime_error("The option \"duration\" belongs to \"graphics3d.debugDraw\". A drawer draws its view again in every frame.");
    }

    if (duration && !(*duration >= 0.0F)) {
        throw std::runtime_error("The option \"duration\" of a debug drawing of 3D must be a number of seconds from 0.");
    }

    return duration.value_or(0.0F);
}

void DebugDraw3DBinding::readCount(const std::optional<lua::Options>& options, const char* field, int least, int& count) {
    if (options) {
        options->read(field, count);
    }

    if (count < least || count > kMaxParts) {
        throw std::runtime_error(std::format("The option \"{}\" of a debug drawing of 3D must be a whole number from {} to {}.", field, least, kMaxParts));
    }
}

// Draws a line with `draw:line(from, to, color[, {thickness, depthTest, duration}])`, whose options every shape takes.
int DebugDraw3DBinding::line(lua_State* L) {
    const Target& target = check(L);
    target.draw->drawLine(lua::Stack::read<math::Vec3>(L, 2), lua::Stack::read<math::Vec3>(L, 3), lua::Stack::read<math::Color>(L, 4), readStyle(L, target, 5));
    return 0;
}

// The world that the view shows, as `draw.world`, or nil for the drawing of every view.
int DebugDraw3DBinding::getWorld(lua_State* L) {
    std::shared_ptr<haylen::graphics3d::RenderWorld3D> world = check(L).draw->getWorld();
    if (world) {
        lua::Userdata::emplace<haylen::graphics3d::RenderWorld3D>(L, std::move(world));
    } else {
        lua_pushnil(L);
    }

    return 1;
}

// Draws a box with `draw:box(center, halfExtents, color[, {rotation, transform}])`, along the axes of the world unless a rotation turns it or a matrix takes its corners.
int DebugDraw3DBinding::box(lua_State* L) {
    const Target& target = check(L);
    std::optional<math::Quat> rotation;
    std::optional<math::Mat4> transform;
    const std::optional<lua::Options> options = lua::Options::find(L, 5, {kStyleFields, kBoxFields});
    if (options) {
        options->read("rotation", rotation);
        options->read("transform", transform);
    }

    if (rotation && transform) {
        throw std::runtime_error("A box of a debug drawing of 3D takes the option \"rotation\" or the option \"transform\", not both. Turn the box in the matrix of \"transform\".");
    }

    const math::Vec3 center = lua::Stack::read<math::Vec3>(L, 2);
    const math::Vec3 halfExtents = lua::Stack::read<math::Vec3>(L, 3);
    const math::Color color = lua::Stack::read<math::Color>(L, 4);
    const DebugDraw3D::Style style = readStyle(target, options);
    if (transform) {
        target.draw->drawBox({center - halfExtents, center + halfExtents}, *transform, color, style);
    } else {
        target.draw->drawBox(center, halfExtents, rotation.value_or(math::Quat::identity()), color, style);
    }

    return 0;
}

// Draws a sphere with `draw:sphere(center, radius, color[, options])`.
int DebugDraw3DBinding::sphere(lua_State* L) {
    const Target& target = check(L);
    target.draw->drawSphere(lua::Stack::read<math::Vec3>(L, 2), lua::Stack::read<float>(L, 3), lua::Stack::read<math::Color>(L, 4), readStyle(L, target, 5));
    return 0;
}

// Draws a circle with `draw:circle(center, normal, radius, color[, options])`.
int DebugDraw3DBinding::circle(lua_State* L) {
    const Target& target = check(L);
    target.draw->drawCircle(lua::Stack::read<math::Vec3>(L, 2), lua::Stack::read<math::Vec3>(L, 3), lua::Stack::read<float>(L, 4), lua::Stack::read<math::Color>(L, 5), readStyle(L, target, 6));
    return 0;
}

// Draws a capsule with `draw:capsule(from, to, radius, color[, options])` between the centers of its caps.
int DebugDraw3DBinding::capsule(lua_State* L) {
    const Target& target = check(L);
    target.draw->drawCapsule(lua::Stack::read<math::Vec3>(L, 2), lua::Stack::read<math::Vec3>(L, 3), lua::Stack::read<float>(L, 4), lua::Stack::read<math::Color>(L, 5), readStyle(L, target, 6));
    return 0;
}

// Draws a cylinder with `draw:cylinder(from, to, radius, color[, options])` between the centers of its ends.
int DebugDraw3DBinding::cylinder(lua_State* L) {
    const Target& target = check(L);
    target.draw->drawCylinder(lua::Stack::read<math::Vec3>(L, 2), lua::Stack::read<math::Vec3>(L, 3), lua::Stack::read<float>(L, 4), lua::Stack::read<math::Color>(L, 5), readStyle(L, target, 6));
    return 0;
}

// Draws an arrow with `draw:arrow(from, to, color[, options])`.
int DebugDraw3DBinding::arrow(lua_State* L) {
    const Target& target = check(L);
    target.draw->drawArrow(lua::Stack::read<math::Vec3>(L, 2), lua::Stack::read<math::Vec3>(L, 3), lua::Stack::read<math::Color>(L, 4), readStyle(L, target, 5));
    return 0;
}

// Draws a cone with `draw:cone(tip, direction, halfAngle, length, color[, options])`, with the half angle in radians.
int DebugDraw3DBinding::cone(lua_State* L) {
    const Target& target = check(L);
    target.draw->drawCone(lua::Stack::read<math::Vec3>(L, 2), lua::Stack::read<math::Vec3>(L, 3), lua::Stack::read<float>(L, 4), lua::Stack::read<float>(L, 5), lua::Stack::read<math::Color>(L, 6), readStyle(L, target, 7));
    return 0;
}

// Draws the lines through a list of points with `draw:polyline(points, color[, {closed}])`.
int DebugDraw3DBinding::polyline(lua_State* L) {
    const Target& target = check(L);
    bool closed = false;
    const std::optional<lua::Options> options = lua::Options::find(L, 4, {kStyleFields, kPolylineFields});
    if (options) {
        options->read("closed", closed);
    }

    lua::Stack::readInto(L, 2, points);
    target.draw->drawPolyline(points, closed, lua::Stack::read<math::Color>(L, 3), readStyle(target, options));
    return 0;
}

// Draws the axes of a placement with `draw:axes(transform, length[, options])`: `x` red, `y` green and `z` blue.
int DebugDraw3DBinding::axes(lua_State* L) {
    const Target& target = check(L);
    target.draw->drawAxes(lua::Stack::read<math::Mat4>(L, 2), lua::Stack::read<float>(L, 3), readStyle(L, target, 4));
    return 0;
}

// Draws a grid with `draw:grid(center, normal, size, color[, {divisions}])`.
int DebugDraw3DBinding::grid(lua_State* L) {
    const Target& target = check(L);
    int divisions = 10;
    const std::optional<lua::Options> options = lua::Options::find(L, 6, {kStyleFields, kGridFields});
    readCount(options, "divisions", 1, divisions);
    target.draw->drawGrid(lua::Stack::read<math::Vec3>(L, 2), lua::Stack::read<math::Vec3>(L, 3), lua::Stack::read<float>(L, 4), divisions, lua::Stack::read<math::Color>(L, 5), readStyle(target, options));
    return 0;
}

// Draws a polar grid with `draw:polarGrid(center, normal, radius, color[, {rings, sectors}])`.
int DebugDraw3DBinding::polarGrid(lua_State* L) {
    const Target& target = check(L);
    int rings = 5;
    int sectors = 12;
    const std::optional<lua::Options> options = lua::Options::find(L, 6, {kStyleFields, kPolarGridFields});
    readCount(options, "rings", 1, rings);
    readCount(options, "sectors", 1, sectors);
    target.draw->drawPolarGrid(lua::Stack::read<math::Vec3>(L, 2), lua::Stack::read<math::Vec3>(L, 3), lua::Stack::read<float>(L, 4), rings, sectors, lua::Stack::read<math::Color>(L, 5), readStyle(target, options));
    return 0;
}

// Draws a part of a plane with `draw:plane(center, normal, size, color[, options])`.
int DebugDraw3DBinding::plane(lua_State* L) {
    const Target& target = check(L);
    target.draw->drawPlane(lua::Stack::read<math::Vec3>(L, 2), lua::Stack::read<math::Vec3>(L, 3), lua::Stack::read<float>(L, 4), lua::Stack::read<math::Color>(L, 5), readStyle(L, target, 6));
    return 0;
}

int DebugDraw3DBinding::shiftOrigin(lua_State* L) {
    check(L).draw->shiftOrigin(lua::Stack::read<math::DVec3>(L, 2));
    return 0;
}

// Draws a label with `draw:text(position, text, color[, {size, duration}])`, centered above the point over every surface, with its size in points of the screen.
int DebugDraw3DBinding::text(lua_State* L) {
    const Target& target = check(L);
    DebugDraw3D::LabelStyle style;
    if (const std::optional<lua::Options> options = lua::Options::find(L, 5, {kTextFields})) {
        options->read("size", style.size);
        style.duration = readDuration(target, options);
    }

    if (!(style.size > 0.0F)) {
        throw std::runtime_error("The option \"size\" of a label of a debug drawing of 3D must be a number of points above 0.");
    }

    target.draw->drawText(lua::Stack::read<math::Vec3>(L, 2), lua::Stack::read<std::string_view>(L, 3), lua::Stack::read<math::Color>(L, 4), style);
    return 0;
}

// Draws the reach of a light of a render world with `draw:light(light, color[, options])`.
int DebugDraw3DBinding::light(lua_State* L) {
    const Target& target = check(L);
    const LightInstance3D& instance = lua::Userdata::check<LightInstance3D>(L, 2);
    const math::Color color = lua::Stack::read<math::Color>(L, 3);
    const DebugDraw3D::Style style = readStyle(L, target, 4);
    DebugShapes3D::drawLight(*target.draw, RenderWorld3DBinding::pushWorldOf(L, 2).getLight(instance), color, style);
    return 0;
}

// Draws what a camera sees with `draw:camera(camera, color[, {aspect, distance}])`.
int DebugDraw3DBinding::camera(lua_State* L) {
    const Target& target = check(L);
    DebugShapes3D::CameraReach reach;
    const std::optional<lua::Options> options = lua::Options::find(L, 4, {kStyleFields, kCameraFields});
    if (options) {
        options->read("aspect", reach.aspect);
        options->read("distance", reach.distance);
    }

    if (!(reach.aspect > 0.0F)) {
        throw std::runtime_error("The option \"aspect\" of the drawing of a camera must be the width of its view divided by its height, a number above 0.");
    }

    DebugShapes3D::drawCamera(*target.draw, lua::Userdata::check<haylen::graphics3d::Camera3D>(L, 2), reach, lua::Stack::read<math::Color>(L, 3), readStyle(target, options));
    return 0;
}

// Draws the box around an instance of a render world, or around the meshes at a node and below it, with `draw:bounds(target, color[, options])`.
int DebugDraw3DBinding::bounds(lua_State* L) {
    const Target& target = check(L);
    const math::Color color = lua::Stack::read<math::Color>(L, 3);
    const DebugDraw3D::Style style = readStyle(L, target, 4);
    if (const MeshInstance3D* instance = lua::Userdata::test<MeshInstance3D>(L, 2)) {
        DebugShapes3D::drawBounds(*target.draw, RenderWorld3DBinding::pushWorldOf(L, 2), *instance, color, style);
        return 0;
    }

    const haylen::nodes3d::Node3D* node = lua::Userdata::test<haylen::nodes3d::Node3D>(L, 2);
    if (node == nullptr) {
        throw std::runtime_error("The drawing of bounds takes an instance of a render world or a node of a 3D tree.");
    }

    if (const std::optional<math::Box3D> box = lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().getBounds(*node)) {
        target.draw->drawBox(*box, color, style);
    }

    return 0;
}

// Draws the bones of a pose with `draw:skeleton(pose, transform, color[, {names}])`.
int DebugDraw3DBinding::skeleton(lua_State* L) {
    const Target& target = check(L);
    const haylen::animation3d::Pose3D& pose = lua::animation3d::Skeleton3DBinding::checkPose(L, 2).pose;
    const math::Mat4 transform = lua::Stack::read<math::Mat4>(L, 3);
    const math::Color color = lua::Stack::read<math::Color>(L, 4);
    bool names = false;
    const std::optional<lua::Options> options = lua::Options::find(L, 5, {kStyleFields, kSkeletonFields});
    if (options) {
        options->read("names", names);
    }

    const DebugDraw3D::Style style = readStyle(target, options);
    DebugShapes3D::drawSkeleton(*target.draw, pose, transform, color, style);
    if (names) {
        DebugShapes3D::drawBoneNames(*target.draw, pose, transform, color, {.duration = style.duration});
    }

    return 0;
}

// Draws the way that a target of a clip travels with `draw:path(clip, name, color[, {transform, points, skeleton}])`.
int DebugDraw3DBinding::path(lua_State* L) {
    const Target& target = check(L);
    DebugShapes3D::PathOptions route;
    const std::optional<lua::Options> options = lua::Options::find(L, 5, {kStyleFields, kPathFields});
    readCount(options, "points", 2, route.points);
    if (options) {
        options->read("transform", route.transform);
        if (lua_getfield(L, 5, "skeleton") != LUA_TNIL) {
            route.skeleton = lua::animation3d::Skeleton3DBinding::checkSkeleton(L, -1);
        }

        lua_pop(L, 1);
    }

    DebugShapes3D::drawPath(*target.draw, lua::animation3d::Clip3DBinding::check(L, 2), lua::Stack::read<std::string_view>(L, 3), route, lua::Stack::read<math::Color>(L, 4), readStyle(target, options));
    return 0;
}

// Draws the normals of a mesh that keeps its data with `draw:normals(mesh, transform, length, color[, options])`.
int DebugDraw3DBinding::normals(lua_State* L) {
    const Target& target = check(L);
    DebugShapes3D::drawNormals(*target.draw, lua::Userdata::check<Mesh3D>(L, 2), lua::Stack::read<math::Mat4>(L, 3), lua::Stack::read<float>(L, 4), lua::Stack::read<math::Color>(L, 5), readStyle(L, target, 6));
    return 0;
}

// Draws the tangents of a mesh that keeps its data with `draw:tangents(mesh, transform, length, color[, options])`.
int DebugDraw3DBinding::tangents(lua_State* L) {
    const Target& target = check(L);
    DebugShapes3D::drawTangents(*target.draw, lua::Userdata::check<Mesh3D>(L, 2), lua::Stack::read<math::Mat4>(L, 3), lua::Stack::read<float>(L, 4), lua::Stack::read<math::Color>(L, 5), readStyle(L, target, 6));
    return 0;
}

template <typename Scripted, auto Tree> bool DebugDraw3DBinding::drawTree(lua_State* L, DebugDraw3D& draw, const DebugShapes3D::TreeOptions& options, math::Color color, const DebugDraw3D::Style& style) {
    const Scripted* scripted = lua::Userdata::test<Scripted>(L, 2);
    if (scripted != nullptr) {
        DebugShapes3D::drawTree(draw, scripted->*Tree, options, color, style);
    }

    return scripted != nullptr;
}

// Draws the boxes of a spatial tree with `draw:tree(structure, color[, {transform, maxDepth}])`.
int DebugDraw3DBinding::tree(lua_State* L) {
    using lua::spatial3d::ScriptedIndex3D;
    using lua::spatial3d::ScriptedMeshBvh3D;
    using ScriptedOctree = ScriptedIndex3D<haylen::spatial3d::Octree3D>;
    using ScriptedBvh = ScriptedIndex3D<haylen::spatial3d::Bvh3D>;
    using ScriptedAabbTree = ScriptedIndex3D<haylen::spatial3d::AabbTree3D>;
    const Target& target = check(L);
    const math::Color color = lua::Stack::read<math::Color>(L, 3);
    DebugShapes3D::TreeOptions boxes;
    const std::optional<lua::Options> options = lua::Options::find(L, 4, {kStyleFields, kTreeFields});
    if (options) {
        options->read("transform", boxes.transform);
        options->read("maxDepth", boxes.maxDepth);
    }

    const DebugDraw3D::Style style = readStyle(target, options);
    const bool drawn = drawTree<ScriptedOctree, &ScriptedOctree::index>(L, *target.draw, boxes, color, style) || drawTree<ScriptedBvh, &ScriptedBvh::index>(L, *target.draw, boxes, color, style) || drawTree<ScriptedAabbTree, &ScriptedAabbTree::index>(L, *target.draw, boxes, color, style) || drawTree<ScriptedMeshBvh3D, &ScriptedMeshBvh3D::mesh>(L, *target.draw, boxes, color, style);
    if (!drawn) {
        throw std::runtime_error("The drawing of a tree takes an octree, a BVH, an AABB tree or the BVH of a mesh of \"haylen.spatial3d\".");
    }

    return 0;
}

void DebugDraw3DBinding::install(lua_State* L) {
    // clang-format off
    lua::ClassBuilder<Target>(L)
        .property("world", &lua::Binding::native<&getWorld>)
        .function("shiftOrigin", &lua::Binding::native<&shiftOrigin>)
        .function("line", &lua::Binding::native<&line>)
        .function("box", &lua::Binding::native<&box>)
        .function("sphere", &lua::Binding::native<&sphere>)
        .function("circle", &lua::Binding::native<&circle>)
        .function("capsule", &lua::Binding::native<&capsule>)
        .function("cylinder", &lua::Binding::native<&cylinder>)
        .function("arrow", &lua::Binding::native<&arrow>)
        .function("cone", &lua::Binding::native<&cone>)
        .function("polyline", &lua::Binding::native<&polyline>)
        .function("axes", &lua::Binding::native<&axes>)
        .function("grid", &lua::Binding::native<&grid>)
        .function("polarGrid", &lua::Binding::native<&polarGrid>)
        .function("plane", &lua::Binding::native<&plane>)
        .function("light", &lua::Binding::native<&light>)
        .function("camera", &lua::Binding::native<&camera>)
        .function("bounds", &lua::Binding::native<&bounds>)
        .function("skeleton", &lua::Binding::native<&skeleton>)
        .function("path", &lua::Binding::native<&path>)
        .function("normals", &lua::Binding::native<&normals>)
        .function("tangents", &lua::Binding::native<&tangents>)
        .function("tree", &lua::Binding::native<&tree>)
        .function("text", &lua::Binding::native<&text>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::graphics3d
