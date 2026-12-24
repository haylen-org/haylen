#include "3d/graphics/RenderWorld3DBinding.hpp"
#include "3d/graphics/FogVolume3DBinding.hpp"

#include <lua.hpp>

#include <algorithm>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <utility>

#include "3d/animation/Skeleton3DBinding.hpp"
#include "3d/animation/Skin3DBinding.hpp"
#include "3d/graphics/Camera3DBinding.hpp"
#include "3d/graphics/Captions3DBinding.hpp"
#include "3d/graphics/ClipGroup3DBinding.hpp"
#include "3d/graphics/Decal3DBinding.hpp"
#include "3d/graphics/GuiPanel3DBinding.hpp"
#include "3d/graphics/LightProbeGrid3DBinding.hpp"
#include "3d/graphics/Lines3DBinding.hpp"
#include "3d/graphics/LodGroup3DBinding.hpp"
#include "3d/graphics/Material3DBinding.hpp"
#include "3d/graphics/Mesh3DBinding.hpp"
#include "3d/graphics/OccluderMesh3DBinding.hpp"
#include "3d/graphics/PointCloud3DBinding.hpp"
#include "3d/graphics/Points3DBinding.hpp"
#include "3d/graphics/ReflectionProbe3DBinding.hpp"
#include "3d/graphics/Splats3DBinding.hpp"
#include "3d/graphics/Sprite3DBinding.hpp"
#include "3d/graphics/Text3DBinding.hpp"
#include "3d/graphics/Volume3DBinding.hpp"
#include "3d/graphics/Water3DBinding.hpp"
#include "3d/lighting/Environment3DBinding.hpp"
#include "3d/lighting/Fog3DBinding.hpp"
#include "3d/lighting/LightProfile3DBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/SceneDepth3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/lua/3d/RayWorlds3D.hpp"
#include "haylen/lua/3d/RenderParts3D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/nodes/World.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "nodes/WorldBinding.hpp"
#include "ui/SurfaceBinding.hpp"

namespace haylen::lua::graphics3d {

using haylen::graphics3d::LightInstance3D;
using haylen::graphics3d::Material3D;
using haylen::graphics3d::MeshInstance3D;
using haylen::graphics3d::OccluderInstance3D;
using haylen::graphics3d::OccluderMesh3D;
using haylen::graphics3d::RenderWorld3D;

int RenderWorld3DBinding::renderWorld(lua_State* L) {
    pushRenderWorld(L, lua::nodes::WorldBinding::check(L, 1));
    return 1;
}

void RenderWorld3DBinding::pushRenderWorld(lua_State* L, haylen::nodes::World& world) {
    const std::shared_ptr<RenderWorld3D> held = lua::Runtime::getEngine(L).getService<haylen::graphics3d::Graphics3DPlugin>().getRenderWorld(world);
    if (lua::nodes::WorldBinding::pushPart(L, world, haylen::graphics3d::Graphics3DPlugin::kWorldPart)) {
        return;
    }

    lua::Userdata::emplace<RenderWorld3D>(L, held);
    lua::nodes::WorldBinding::keepPart(L, world, haylen::graphics3d::Graphics3DPlugin::kWorldPart, -1);
}

RenderWorld3D& RenderWorld3DBinding::checkWorld(lua_State* L, int index) {
    return lua::Userdata::check<RenderWorld3D>(L, index);
}

template <typename Handle> Handle RenderWorld3DBinding::checkOwn(lua_State* L, int world, int index) {
    const Handle handle = lua::Userdata::check<Handle>(L, index);
    lua::Userdata::pushField(L, index, "world");
    const bool own = lua_rawequal(L, -1, world) != 0;
    lua_pop(L, 1);
    if (!own) {
        if constexpr (std::is_same_v<Handle, LightInstance3D>) {
            throw std::runtime_error("This light belongs to another render world.");
        } else if constexpr (std::is_same_v<Handle, OccluderInstance3D>) {
            throw std::runtime_error("This occluder belongs to another render world.");
        } else {
            throw std::runtime_error("This mesh instance belongs to another render world.");
        }
    }

    return handle;
}

RenderWorld3D& RenderWorld3DBinding::pushWorldOf(lua_State* L, int index) {
    lua::Userdata::pushField(L, index, "world");
    return checkWorld(L, -1);
}

std::vector<Material3D> RenderWorld3DBinding::readMaterials(lua_State* L, int index, const char* field) {
    const int list = lua_absindex(L, index);
    if (!lua_istable(L, list)) {
        throw std::runtime_error(std::format("The value of \"{}\" must be a list of materials.", field));
    }

    std::vector<Material3D> materials;
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, list));
    materials.reserve(static_cast<std::size_t>(count));
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_rawgeti(L, list, item);
        const Material3D* material = lua::Userdata::test<Material3D>(L, -1);
        if (material == nullptr) {
            throw std::runtime_error(std::format("The item {} of \"{}\" is not a material. Make materials with \"graphics3d.newMaterial\".", item, field));
        }

        materials.push_back(*material);
        lua_pop(L, 1);
    }

    return materials;
}

// Adds an instance with `world:add(options)`, whose options are the properties of an instance, with `mesh` and `materials` required, or a part that a module made, such as an emitter of particles, with `world:add(part)`, which returns the part.
int RenderWorld3DBinding::add(lua_State* L) {
    RenderWorld3D& world = checkWorld(L, 1);
    if (const std::shared_ptr<RenderWorld3D::Part> part = lua::RenderParts3D::test(L, 2)) {
        world.addPart(part);
        lua::Userdata::setField(L, 2, "world", 1);
        lua_pushvalue(L, 2);
        return 1;
    }

    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kInstanceFields});

    RenderWorld3D::InstanceOptions options;
    fields.read("mesh", options.mesh);
    lua_getfield(L, 2, "materials");
    if (!lua_isnil(L, -1)) {
        options.materials = readMaterials(L, -1, "materials");
    }
    lua_pop(L, 1);
    fields.read("transform", options.transform);
    fields.read("tint", options.tint);
    fields.read("customData", options.customData);
    fields.read("attributes", options.attributes);
    fields.read("lightMapPlace", options.lightMapPlace);
    fields.read("layers", options.layers);
    fields.read("stencil", options.stencil);
    fields.read("castsShadows", options.castsShadows);
    fields.read("receivesShadows", options.receivesShadows);
    fields.read("shadowOnly", options.shadowOnly);
    fields.read("visible", options.visible);
    fields.read("minDistance", options.minDistance);
    fields.read("maxDistance", options.maxDistance);
    fields.read("lodBias", options.lodBias);
    fields.read("sortPoint", options.sortPoint);
    fields.read("lodGroupLevel", options.lodGroupLevel);
    if (fields.push("lodGroup")) {
        options.lodGroup = LodGroup3DBinding::readGroup(L, lua_gettop(L), 1);
        lua_pop(L, 1);
    }

    if (fields.push("clipGroup")) {
        options.clipGroup = ClipGroup3DBinding::readGroup(L, lua_gettop(L), 1);
        lua_pop(L, 1);
    }

    fields.read("culled", options.culled);
    fields.read("dualQuaternions", options.dualQuaternions);
    lua_getfield(L, 2, "outline");
    options.outline = readOutline(L);
    lua_pop(L, 1);

    const MeshInstance3D instance = world.add(options);
    lua::Userdata::emplace<MeshInstance3D>(L, instance);
    lua::Userdata::setField(L, -1, "world", 1);
    return 1;
}

// Takes a mesh instance or a part, such as a sprite or an emitter of particles, out of the world with `world:remove(thing)`.
int RenderWorld3DBinding::remove(lua_State* L) {
    RenderWorld3D& world = checkWorld(L, 1);
    if (const std::shared_ptr<RenderWorld3D::Part> part = lua::RenderParts3D::test(L, 2)) {
        if (part->isInWorld() && !part->isInWorld(world)) {
            throw std::invalid_argument("This part belongs to another render world. Remove it from the world that you added it to.");
        }

        world.removePart(*part);
        return 0;
    }

    world.remove(checkOwn<MeshInstance3D>(L, 1, 2));
    return 0;
}

// Returns a table of the nearest hit, with the submesh and the triangle counted from 1, or nil.
int RenderWorld3DBinding::raycast(lua_State* L) {
    const RenderWorld3D& world = checkWorld(L, 1);
    const auto ray = lua::Stack::read<haylen::math::Ray3D>(L, 2);
    const std::optional<RenderWorld3D::Hit> hit = world.raycast(ray, readRaycastOptions(L, 3));
    if (!hit) {
        lua_pushnil(L);
        return 1;
    }

    pushHit(L, *hit, 1);
    return 1;
}

int RenderWorld3DBinding::raycastAll(lua_State* L) {
    const RenderWorld3D& world = checkWorld(L, 1);
    const auto ray = lua::Stack::read<haylen::math::Ray3D>(L, 2);
    std::vector<RenderWorld3D::Hit> hits;
    world.raycastAll(ray, hits, readRaycastOptions(L, 3));
    lua_createtable(L, static_cast<int>(hits.size()), 0);
    for (std::size_t index = 0; index < hits.size(); ++index) {
        pushHit(L, hits[index], 1);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Returns what a frustum reaches with `world:queryFrustum(frustum[, {layers, hidden, camera, viewSize, whole, inverted}])`, a list of tables `{instance, copy, part}`.
int RenderWorld3DBinding::queryFrustum(lua_State* L) {
    const RenderWorld3D& world = checkWorld(L, 1);
    const auto frustum = lua::Stack::read<haylen::math::Frustum3D>(L, 2);
    RenderWorld3D::FrustumOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kFrustumFields, kRaycastFields})) {
        fields->read("whole", options.whole);
        fields->read("inverted", options.inverted);
        readRaycastFields(L, *fields, options.reach);
    }

    std::vector<RenderWorld3D::Reached> found;
    world.queryFrustum(frustum, found, options);
    lua_createtable(L, static_cast<int>(found.size()), 0);
    for (std::size_t index = 0; index < found.size(); ++index) {
        lua_createtable(L, 0, 3);
        setInstance(L, found[index].instance, 1);
        lua::Stack::push(L, found[index].copy + 1);
        lua_setfield(L, -2, "copy");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Hands a pointer that an aim casts into the world to what its ray meets first with `world:point(ray, kind[, {id, device, button, scrollX, scrollY, layers, hidden}])`, and returns whether a panel took it.
int RenderWorld3DBinding::point(lua_State* L) {
    RenderWorld3D& world = checkWorld(L, 1);
    const auto ray = lua::Stack::read<haylen::math::Ray3D>(L, 2);
    haylen::ui::PointerEvent event;
    event.kind = lua::Stack::read<haylen::ui::PointerEvent::Kind>(L, 3);
    RenderWorld3D::RaycastOptions options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 4, {lua::ui::SurfaceBinding::kPointerOptions, kRaycastFields})) {
        lua::ui::SurfaceBinding::readPointerOptions(*fields, event);
        readRaycastFields(L, *fields, options);
    }

    lua::Stack::push(L, world.point(event, ray, options));
    return 1;
}

RenderWorld3DBinding::Segments::Segments(lua_State* L, const RenderWorld3D& value, int options) : world(value) {
    if (options != 0) {
        const lua::Options fields = lua::Options::unchecked(L, options);
        fields.read("layers", filter.layers);
        fields.read("hidden", filter.hidden);
    }
}

std::optional<haylen::math::RayHit3D> RenderWorld3DBinding::Segments::operator()(const haylen::math::Ray3D& segment) const {
    const std::optional<RenderWorld3D::Hit> met = world.raycast(segment, filter);
    if (!met) {
        return std::nullopt;
    }

    return haylen::math::RayHit3D{.point = met->point, .normal = met->normal, .distance = met->distance, .fraction = segment.fractionAt(met->distance)};
}

RenderWorld3D::RaycastOptions RenderWorld3DBinding::readRaycastOptions(lua_State* L, int index) {
    RenderWorld3D::RaycastOptions options;
    if (!lua_isnoneornil(L, index)) {
        luaL_checktype(L, index, LUA_TTABLE);
        const lua::Options fields(L, index, {kRaycastFields, kThresholdFields});
        readRaycastFields(L, fields, options);
        fields.read("threshold", options.threshold);
        fields.read("screenThreshold", options.screenThreshold);
    }

    return options;
}

// The view of a camera covers the visible part of the screen unless the options give another size. The options keep the camera, which the stack of the call holds, until the call ends.
void RenderWorld3DBinding::readRaycastFields(lua_State* L, const lua::Options& fields, RenderWorld3D::RaycastOptions& options) {
    fields.read("layers", options.layers);
    fields.read("hidden", options.hidden);
    if (fields.push("camera")) {
        haylen::core::Engine& engine = lua::Runtime::getEngine(L);
        options.camera = &lua::Userdata::check<haylen::graphics3d::Camera3D>(L, -1);
        options.viewSize = haylen::graphics3d::Graphics3DPlugin::getViewSize(engine, *options.camera, engine.getService<haylen::graphics::Viewport>().getVisibleRect());
        lua_pop(L, 1);
    }

    fields.read("viewSize", options.viewSize);
}

void RenderWorld3DBinding::pushHit(lua_State* L, const RenderWorld3D::Hit& hit, int world) {
    lua_createtable(L, 0, 12);
    setInstance(L, hit.instance, world);
    setHit(L, hit);
}

void RenderWorld3DBinding::setHit(lua_State* L, const RenderWorld3D::Hit& hit) {
    setPlace(L, hit.copy, hit.submesh, hit.point, hit.distance);
    if (!hit.cap) {
        lua::Stack::push(L, hit.triangle + 1);
        lua_setfield(L, -2, "triangle");
    }

    lua::Stack::push(L, hit.normal);
    lua_setfield(L, -2, "normal");
    lua::Stack::push(L, hit.smoothNormal);
    lua_setfield(L, -2, "smoothNormal");
    lua::Stack::push(L, hit.uv);
    lua_setfield(L, -2, "uv");
    lua::Stack::push(L, hit.front);
    lua_setfield(L, -2, "front");
    lua::Stack::push(L, hit.cap);
    lua_setfield(L, -2, "cap");
}

void RenderWorld3DBinding::pushPick(lua_State* L, const haylen::graphics3d::Renderer3D::Pick& pick, int world) {
    lua_createtable(L, 0, 6);
    setInstance(L, pick.instance, world);
    setPlace(L, pick.copy, pick.submesh, pick.point, pick.distance);
}

void RenderWorld3DBinding::setInstance(lua_State* L, MeshInstance3D instance, int world) {
    lua::Userdata::emplace<MeshInstance3D>(L, instance);
    lua::Userdata::setField(L, -1, "world", world);
    lua_setfield(L, -2, "instance");
    if (pushPart(L, lua::Userdata::check<RenderWorld3D>(L, world).findPart(instance), world)) {
        lua_setfield(L, -2, "part");
    }
}

void RenderWorld3DBinding::setPlace(lua_State* L, std::uint32_t copy, std::uint32_t submesh, haylen::math::Vec3 point, float distance) {
    lua::Stack::push(L, copy + 1);
    lua_setfield(L, -2, "copy");
    lua::Stack::push(L, submesh + 1);
    lua_setfield(L, -2, "submesh");
    lua::Stack::push(L, point);
    lua_setfield(L, -2, "point");
    lua::Stack::push(L, distance);
    lua_setfield(L, -2, "distance");
}

bool RenderWorld3DBinding::pushPart(lua_State* L, const std::shared_ptr<RenderWorld3D::Part>& part, int world) {
    if (!lua::RenderParts3D::push(L, part)) {
        return false;
    }

    lua::Userdata::setField(L, -1, "world", world);
    return true;
}

std::optional<RenderWorld3D::Outline> RenderWorld3DBinding::readOutline(lua_State* L) {
    if (lua_isnil(L, -1) || (lua_isboolean(L, -1) && lua_toboolean(L, -1) == 0)) {
        return std::nullopt;
    }

    RenderWorld3D::Outline outline;
    if (lua_isboolean(L, -1)) {
        return outline;
    }

    lua::Table::requireType(L, "outline", LUA_TTABLE);
    const int table = lua_gettop(L);
    const lua::Options fields(L, table, {kOutlineFields});
    fields.read("color", outline.color);
    fields.read("width", outline.width);
    fields.read("hiddenOpacity", outline.hiddenOpacity);
    fields.read("hiddenColor", outline.hiddenColor);
    fields.read("glow", outline.glow);
    fields.read("pulse", outline.pulse);
    return outline;
}

void RenderWorld3DBinding::pushOutline(lua_State* L, const std::optional<RenderWorld3D::Outline>& outline) {
    if (!outline) {
        lua_pushnil(L);
        return;
    }

    lua_createtable(L, 0, static_cast<int>(kOutlineFields.size()));
    lua::Stack::push(L, outline->color);
    lua_setfield(L, -2, "color");
    lua_pushnumber(L, outline->width);
    lua_setfield(L, -2, "width");
    lua_pushnumber(L, outline->hiddenOpacity);
    lua_setfield(L, -2, "hiddenOpacity");
    lua::Stack::push(L, outline->hiddenColor);
    lua_setfield(L, -2, "hiddenColor");
    lua_pushnumber(L, outline->glow);
    lua_setfield(L, -2, "glow");
    lua_pushnumber(L, outline->pulse);
    lua_setfield(L, -2, "pulse");
}

int RenderWorld3DBinding::getOutline(lua_State* L) {
    const MeshInstance3D instance = lua::Userdata::check<MeshInstance3D>(L, 1);
    pushOutline(L, pushWorldOf(L, 1).getOutline(instance));
    return 1;
}

int RenderWorld3DBinding::setOutline(lua_State* L) {
    const MeshInstance3D instance = lua::Userdata::check<MeshInstance3D>(L, 1);
    lua_settop(L, 3);
    const std::optional<RenderWorld3D::Outline> outline = readOutline(L);
    pushWorldOf(L, 1).setOutline(instance, outline);
    return 0;
}

int RenderWorld3DBinding::getSplats(lua_State* L) {
    const MeshInstance3D instance = lua::Userdata::check<MeshInstance3D>(L, 1);
    const std::optional<haylen::graphics3d::Splats3D>& splats = pushWorldOf(L, 1).getSplats(instance);
    if (!splats) {
        lua_pushnil(L);
        return 1;
    }

    lua::Userdata::emplace<haylen::graphics3d::Splats3D>(L, *splats);
    return 1;
}

int RenderWorld3DBinding::setSplats(lua_State* L) {
    const MeshInstance3D instance = lua::Userdata::check<MeshInstance3D>(L, 1);
    const haylen::graphics3d::Splats3D& splats = lua::Userdata::check<haylen::graphics3d::Splats3D>(L, 3);
    pushWorldOf(L, 1).setSplats(instance, splats);
    return 0;
}

int RenderWorld3DBinding::getMinDistance(lua_State* L) {
    const MeshInstance3D instance = lua::Userdata::check<MeshInstance3D>(L, 1);
    lua::Stack::push(L, pushWorldOf(L, 1).getDrawDistance(instance).x);
    return 1;
}

int RenderWorld3DBinding::setMinDistance(lua_State* L) {
    const MeshInstance3D instance = lua::Userdata::check<MeshInstance3D>(L, 1);
    const auto value = lua::Stack::read<float>(L, 3);
    RenderWorld3D& world = pushWorldOf(L, 1);
    world.setDrawDistance(instance, value, world.getDrawDistance(instance).y);
    return 0;
}

int RenderWorld3DBinding::getMaxDistance(lua_State* L) {
    const MeshInstance3D instance = lua::Userdata::check<MeshInstance3D>(L, 1);
    lua::Stack::push(L, pushWorldOf(L, 1).getDrawDistance(instance).y);
    return 1;
}

int RenderWorld3DBinding::setMaxDistance(lua_State* L) {
    const MeshInstance3D instance = lua::Userdata::check<MeshInstance3D>(L, 1);
    const auto value = lua::Stack::read<float>(L, 3);
    RenderWorld3D& world = pushWorldOf(L, 1);
    world.setDrawDistance(instance, world.getDrawDistance(instance).x, value);
    return 0;
}

int RenderWorld3DBinding::teleport(lua_State* L) {
    RenderWorld3D& world = checkWorld(L, 1);
    world.teleport(checkOwn<MeshInstance3D>(L, 1, 2), lua::Stack::read<haylen::math::Mat4>(L, 3));
    return 0;
}

template <typename Handle, auto Contains> int RenderWorld3DBinding::contains(lua_State* L) {
    const RenderWorld3D& world = checkWorld(L, 1);
    const Handle handle = lua::Userdata::check<Handle>(L, 2);
    lua::Userdata::pushField(L, 2, "world");
    const bool own = lua_rawequal(L, -1, 1) != 0;
    lua_pushboolean(L, own && (world.*Contains)(handle) ? 1 : 0);
    return 1;
}

// Whether the world holds a mesh instance or a part with `world:contains(thing)`.
int RenderWorld3DBinding::containsThing(lua_State* L) {
    const RenderWorld3D& world = checkWorld(L, 1);
    if (const std::shared_ptr<RenderWorld3D::Part> part = lua::RenderParts3D::test(L, 2)) {
        lua::Stack::push(L, part->isInWorld(world));
        return 1;
    }

    return contains<MeshInstance3D, &RenderWorld3D::contains>(L);
}

MeshInstance3D RenderWorld3DBinding::checkInstance(lua_State* L, int world, int value) {
    return checkOwn<MeshInstance3D>(L, world, value);
}

std::span<const MeshInstance3D> RenderWorld3DBinding::readInstances(lua_State* L, int index) {
    return InstanceList3D::read(L, index, 1, "This list of mesh instances belongs to another render world.");
}

// Makes a list of instances of the world with `world:newInstanceList([instances])`.
int RenderWorld3DBinding::newInstanceList(lua_State* L) {
    static_cast<void>(checkWorld(L, 1));
    InstanceList3D::push(L, 1, 2);
    return 1;
}

// The floats of the buffer at `index` from the position `first` at `index + 1`, of which the instances take `floats` each.
std::span<const float> RenderWorld3DBinding::readPlaces(lua_State* L, int index, std::size_t instances, std::size_t floats) {
    const std::span<float> values = lua::Userdata::check<haylen::core::FloatBuffer>(L, index).getValues();
    const lua_Integer first = luaL_optinteger(L, index + 1, 1);
    luaL_argcheck(L, first >= 1 && static_cast<std::size_t>(first) <= values.size() + 1, index + 1, "the first position is outside the buffer");
    const std::span<const float> available = values.subspan(static_cast<std::size_t>(first - 1));
    if (available.size() < instances * floats) {
        throw std::runtime_error(std::format("Placing the mesh instances needs {} floats for each one, {} in all, and the buffer holds {} from the first position.", floats, instances * floats, available.size()));
    }

    return available.first(instances * floats);
}

// Places many instances with `world:setTransforms(instances, buffer[, first])`, 16 floats for each instance from the position `first`, which hold its matrix by columns.
int RenderWorld3DBinding::setTransforms(lua_State* L) {
    RenderWorld3D& world = checkWorld(L, 1);
    const std::span<const MeshInstance3D> instances = readInstances(L, 2);
    world.setTransforms(instances, readPlaces(L, 3, instances.size(), 16));
    return 0;
}

// Places many instances with `world:writeTransforms(instances, buffer[, first][, options])`, 7 floats for each instance from the position `first`, which hold its position and rotation as 3D physics bodies and 3D nodes hand them over.
int RenderWorld3DBinding::writeTransforms(lua_State* L) {
    RenderWorld3D& world = checkWorld(L, 1);
    const std::span<const MeshInstance3D> instances = readInstances(L, 2);
    const std::span<const float> places = readPlaces(L, 3, instances.size(), RenderWorld3D::kTransformFloats);
    RenderWorld3D::TransformOptions options;
    if (!lua_isnoneornil(L, 5)) {
        luaL_checktype(L, 5, LUA_TTABLE);
        const lua::Options fields(L, 5, {kTransformFields});
        fields.read("scale", options.scale);
    }

    world.writeTransforms(instances, places, options);
    return 0;
}

int RenderWorld3DBinding::setBatch(lua_State* L) {
    RenderWorld3D& world = checkWorld(L, 1);
    const MeshInstance3D instance = checkOwn<MeshInstance3D>(L, 1, 2);
    if (const haylen::graphics::Buffer* records = lua::Userdata::test<haylen::graphics::Buffer>(L, 3)) {
        const lua::Options fields(L, 4, {kWrittenFields});
        std::optional<std::size_t> count;
        std::optional<haylen::math::Box3D> bounds;
        fields.read("count", count);
        fields.read("bounds", bounds);
        if (!count || !bounds) {
            throw std::invalid_argument("The written copies of a batch need a \"count\" and the \"bounds\" that hold them.");
        }

        world.setBatch(instance, {.records = *records, .count = *count, .bounds = *bounds});
        return 0;
    }

    const std::span<const float> copies = lua::Userdata::check<haylen::core::FloatBuffer>(L, 3).getValues();
    world.setBatch(instance, copies, readCopyFloats(L, 4));
    return 0;
}

// The float buffers of the lists of a batch live in the table of its options, which the call keeps on its stack.
haylen::graphics3d::Copies3D::Floats RenderWorld3DBinding::readCopyFloats(lua_State* L, int index) {
    haylen::graphics3d::Copies3D::Floats floats;
    const std::optional<lua::Options> fields = lua::Options::find(L, index, {kCopyFields});
    if (!fields) {
        return floats;
    }

    const std::array<std::pair<const char*, std::span<const float>*>, 5> lists{{{"tints", &floats.tints}, {"customData", &floats.customData}, {"attributes", &floats.attributes}, {"lightMapPlaces", &floats.lightMapPlaces}, {"visible", &floats.visible}}};
    for (const auto& [name, values] : lists) {
        if (fields->push(name)) {
            *values = lua::Userdata::check<haylen::core::FloatBuffer>(L, -1).getValues();
            lua_pop(L, 1);
        }
    }

    return floats;
}

int RenderWorld3DBinding::getAttributes(lua_State* L) {
    const MeshInstance3D instance = lua::Userdata::check<MeshInstance3D>(L, 1);
    const std::span<const haylen::math::Vec4> attributes = pushWorldOf(L, 1).getAttributes(instance);
    lua::Stack::push(L, std::vector<haylen::math::Vec4>(attributes.begin(), attributes.end()));
    return 1;
}

int RenderWorld3DBinding::setAttributes(lua_State* L) {
    const MeshInstance3D instance = lua::Userdata::check<MeshInstance3D>(L, 1);
    const auto attributes = lua::Stack::read<std::vector<haylen::math::Vec4>>(L, 3);
    pushWorldOf(L, 1).setAttributes(instance, attributes);
    return 0;
}

int RenderWorld3DBinding::clearBatch(lua_State* L) {
    RenderWorld3D& world = checkWorld(L, 1);
    world.clearBatch(checkOwn<MeshInstance3D>(L, 1, 2));
    return 0;
}

int RenderWorld3DBinding::getBatched(lua_State* L) {
    const MeshInstance3D instance = lua::Userdata::check<MeshInstance3D>(L, 1);
    const RenderWorld3D& world = pushWorldOf(L, 1);
    lua_pushboolean(L, world.isBatched(instance) ? 1 : 0);
    return 1;
}

int RenderWorld3DBinding::getBatchSize(lua_State* L) {
    const MeshInstance3D instance = lua::Userdata::check<MeshInstance3D>(L, 1);
    const RenderWorld3D& world = pushWorldOf(L, 1);
    const RenderWorld3D::Batch& batch = world.getBatch(instance);
    lua_pushinteger(L, static_cast<lua_Integer>(batch.written ? batch.written->count : batch.copies.transforms.size()));
    return 1;
}

int RenderWorld3DBinding::getTime(lua_State* L) {
    lua_pushnumber(L, checkWorld(L, 1).getTime());
    return 1;
}

int RenderWorld3DBinding::setTime(lua_State* L) {
    checkWorld(L, 1).setTime(luaL_checknumber(L, 3));
    return 0;
}

int RenderWorld3DBinding::getTimeScale(lua_State* L) {
    lua_pushnumber(L, checkWorld(L, 1).getTimeScale());
    return 1;
}

int RenderWorld3DBinding::setTimeScale(lua_State* L) {
    checkWorld(L, 1).setTimeScale(static_cast<float>(luaL_checknumber(L, 3)));
    return 0;
}

// A world without an environment reads `nil`, which also takes its environment away.
int RenderWorld3DBinding::getEnvironment(lua_State* L) {
    const std::optional<haylen::lighting3d::Environment3D>& environment = checkWorld(L, 1).getEnvironment();
    if (!environment) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, *environment);
    return 1;
}

int RenderWorld3DBinding::setEnvironment(lua_State* L) {
    checkWorld(L, 1).setEnvironment(lua_isnil(L, 3) ? std::nullopt : std::optional(lua::Stack::read<haylen::lighting3d::Environment3D>(L, 3)));
    return 0;
}

// A world without a fog reads `nil`, which also takes its fog away.
int RenderWorld3DBinding::getFog(lua_State* L) {
    const std::optional<haylen::lighting3d::Fog3D>& fog = checkWorld(L, 1).getFog();
    if (!fog) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, *fog);
    return 1;
}

int RenderWorld3DBinding::setFog(lua_State* L) {
    checkWorld(L, 1).setFog(lua_isnil(L, 3) ? std::nullopt : std::optional(lua::Stack::read<haylen::lighting3d::Fog3D>(L, 3)));
    return 0;
}

int RenderWorld3DBinding::getEnvironmentRotation(lua_State* L) {
    lua::Stack::push(L, checkWorld(L, 1).getEnvironmentRotation());
    return 1;
}

int RenderWorld3DBinding::setEnvironmentRotation(lua_State* L) {
    checkWorld(L, 1).setEnvironmentRotation(lua::Stack::read<haylen::math::Quat>(L, 3));
    return 0;
}

int RenderWorld3DBinding::getSize(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(checkWorld(L, 1).size()));
    return 1;
}

// Adds a light with `world:addLight([options])`, whose options are the properties of a light.
int RenderWorld3DBinding::addLight(lua_State* L) {
    RenderWorld3D& world = checkWorld(L, 1);
    haylen::lighting3d::Light3D options;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kLightFields});
        fields.read("type", options.type);
        fields.read("color", options.color);
        fields.read("groundColor", options.groundColor);
        fields.read("temperature", options.temperature);
        fields.read("intensity", options.intensity);
        fields.read("intensityUnit", options.intensityUnit);
        fields.read("specular", options.specular);
        fields.read("fogIntensity", options.fogIntensity);
        fields.read("layers", options.layers);
        fields.read("position", options.position);
        fields.read("direction", options.direction);
        fields.read("range", options.range);
        fields.read("maxDistance", options.maxDistance);
        fields.read("fadeDistance", options.fadeDistance);
        fields.read("innerConeAngle", options.innerConeAngle);
        fields.read("outerConeAngle", options.outerConeAngle);
        fields.read("castsShadows", options.castsShadows);
        fields.read("shadowMethod", options.shadowMethod);
        fields.read("shadowPlane", options.shadowPlane);
        fields.read("shadowMapSize", options.shadowMapSize);
        fields.read("shadowCascades", options.shadowCascades);
        fields.read("shadowDistance", options.shadowDistance);
        fields.read("shadowCascadeSplit", options.shadowCascadeSplit);
        fields.read("shadowCascadeBlend", options.shadowCascadeBlend);
        fields.read("shadowDistanceFade", options.shadowDistanceFade);
        fields.read("shadowBias", options.shadowBias);
        fields.read("shadowNormalBias", options.shadowNormalBias);
        fields.read("shadowFilter", options.shadowFilter);
        fields.read("sourceRadius", options.sourceRadius);
        fields.read("sourceAngle", options.sourceAngle);
        fields.read("skyBody", options.skyBody);
        fields.read("shadowBlur", options.shadowBlur);
        fields.read("shadowLeakReduction", options.shadowLeakReduction);
        fields.read("shadowIntensity", options.shadowIntensity);
        fields.read("shadowMask", options.shadowMask);
        fields.read("contactShadows", options.contactShadows);
        fields.read("lensFlare", options.lensFlare);
        fields.read("lightShafts", options.lightShafts);
        fields.read("size", options.size);
        fields.read("widthAxis", options.widthAxis);
        fields.read("profile", options.profile);
        fields.read("cookie", options.cookie);
        fields.read("visible", options.visible);
    }

    const LightInstance3D light = world.addLight(options);
    lua::Userdata::emplace<LightInstance3D>(L, light);
    lua::Userdata::setField(L, -1, "world", 1);
    return 1;
}

int RenderWorld3DBinding::removeLight(lua_State* L) {
    RenderWorld3D& world = checkWorld(L, 1);
    world.removeLight(checkOwn<LightInstance3D>(L, 1, 2));
    return 0;
}

int RenderWorld3DBinding::getLightCount(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(checkWorld(L, 1).getLightCount()));
    return 1;
}

int RenderWorld3DBinding::addOccluder(lua_State* L) {
    RenderWorld3D& world = checkWorld(L, 1);
    RenderWorld3D::OccluderOptions options;
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kOccluderFields});
    fields.read("transform", options.transform);
    fields.read("size", options.size);
    fields.read("layers", options.layers);
    if (fields.push("mesh")) {
        options.mesh = readOccluderMesh(L, lua_gettop(L));
        lua_pop(L, 1);
    }

    const OccluderInstance3D occluder = world.addOccluder(options);
    lua::Userdata::emplace<OccluderInstance3D>(L, occluder);
    lua::Userdata::setField(L, -1, "world", 1);
    return 1;
}

int RenderWorld3DBinding::removeOccluder(lua_State* L) {
    RenderWorld3D& world = checkWorld(L, 1);
    world.removeOccluder(checkOwn<OccluderInstance3D>(L, 1, 2));
    return 0;
}

int RenderWorld3DBinding::requestSceneDepth(lua_State* L) {
    const std::shared_ptr<const haylen::graphics3d::SceneDepth3D> depth = checkWorld(L, 1).requestSceneDepth();
    if (!depth->isDrawn()) {
        lua_pushnil(L);
        return 1;
    }

    const haylen::graphics3d::SceneDepth3D::Sight& sight = depth->getSight();
    lua_createtable(L, 0, 7);
    lua::Stack::push(L, depth->getTexture());
    lua_setfield(L, -2, "texture");
    lua::Stack::push(L, sight.eye);
    lua_setfield(L, -2, "eye");
    lua::Stack::push(L, sight.axes[0]);
    lua_setfield(L, -2, "right");
    lua::Stack::push(L, sight.axes[1]);
    lua_setfield(L, -2, "up");
    lua::Stack::push(L, sight.axes[2]);
    lua_setfield(L, -2, "back");
    lua::Stack::push(L, haylen::math::Vec4{sight.projection[0], sight.projection[1], sight.projection[2], sight.projection[3]});
    lua_setfield(L, -2, "projection");
    lua::Stack::push(L, haylen::math::Vec4{sight.offsets[0], sight.offsets[1], sight.offsets[2], sight.offsets[3]});
    lua_setfield(L, -2, "offsets");
    return 1;
}

int RenderWorld3DBinding::getOccluderCount(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(checkWorld(L, 1).getOccluderCount()));
    return 1;
}

template <auto Getter> int RenderWorld3DBinding::getProperty(lua_State* L) {
    const MeshInstance3D instance = lua::Userdata::check<MeshInstance3D>(L, 1);
    const RenderWorld3D& world = pushWorldOf(L, 1);
    lua::Stack::push(L, (world.*Getter)(instance));
    return 1;
}

template <auto Setter, typename Value> int RenderWorld3DBinding::setProperty(lua_State* L) {
    const MeshInstance3D instance = lua::Userdata::check<MeshInstance3D>(L, 1);
    const Value value = lua::Stack::read<Value>(L, 3);
    RenderWorld3D& world = pushWorldOf(L, 1);
    (world.*Setter)(instance, value);
    return 0;
}

std::span<float> RenderWorld3DBinding::takeFloats(std::span<float> values, std::size_t count, std::string_view what) {
    if (values.size() < count) {
        throw std::invalid_argument(std::format("The {} of the mesh instance take {} values, while the buffer holds {} from its first one.", what, count, values.size()));
    }

    return values.first(count);
}

// Bends an instance by the rows of a palette with `instance:setPalette(buffer[, first])`, 12 floats for each joint of the skin of its mesh from the position `first`, as `PoseBatch3D:readPalettes` writes them.
int RenderWorld3DBinding::setPalette(lua_State* L) {
    const MeshInstance3D instance = lua::Userdata::check<MeshInstance3D>(L, 1);
    const std::span<float> values = lua::core::FloatBufferBinding::readRange(L, 2);
    RenderWorld3D& world = pushWorldOf(L, 1);
    world.setPalette(instance, std::span<const float>(takeFloats(values, world.getPalette(instance).size(), "rows of the palette")));
    return 0;
}

// Writes the rows of the palette of an instance into a float buffer from the position `first` with `instance:readPalette(buffer[, first])`.
int RenderWorld3DBinding::readPalette(lua_State* L) {
    const MeshInstance3D instance = lua::Userdata::check<MeshInstance3D>(L, 1);
    const std::span<float> values = lua::core::FloatBufferBinding::readRange(L, 2);
    const RenderWorld3D& world = pushWorldOf(L, 1);
    const std::span<const float> palette = world.getPalette(instance);
    std::ranges::copy(palette, takeFloats(values, palette.size(), "rows of the palette").begin());
    return 0;
}

// Bends an instance by the palette of a pose of a skin with `instance:setPose(skin, pose)`.
int RenderWorld3DBinding::setPose(lua_State* L) {
    const MeshInstance3D instance = lua::Userdata::check<MeshInstance3D>(L, 1);
    const std::shared_ptr<const haylen::animation3d::Skin3D> skin = lua::animation3d::Skin3DBinding::checkSkin(L, 2);
    const lua::animation3d::ScriptedPose3D& pose = lua::animation3d::Skeleton3DBinding::checkPose(L, 3);
    pushWorldOf(L, 1).setPose(instance, *skin, pose.pose);
    return 0;
}

int RenderWorld3DBinding::getMorphWeights(lua_State* L) {
    const MeshInstance3D instance = lua::Userdata::check<MeshInstance3D>(L, 1);
    const std::span<const float> values = pushWorldOf(L, 1).getMorphWeights(instance);
    lua_createtable(L, static_cast<int>(values.size()), 0);
    for (std::size_t target = 0; target < values.size(); ++target) {
        lua_pushnumber(L, values[target]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(target + 1));
    }

    return 1;
}

int RenderWorld3DBinding::setMorphWeightList(lua_State* L) {
    const MeshInstance3D instance = lua::Userdata::check<MeshInstance3D>(L, 1);
    luaL_checktype(L, 3, LUA_TTABLE);
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, 3));
    weights.clear();
    for (lua_Integer target = 1; target <= count; ++target) {
        lua_rawgeti(L, 3, target);
        lua::Table::requireItemType(L, "morphWeights", target, LUA_TNUMBER);
        weights.push_back(static_cast<float>(lua_tonumber(L, -1)));
        lua_pop(L, 1);
    }

    pushWorldOf(L, 1).setMorphWeights(instance, weights);
    return 0;
}

// Moves an instance by the weights of its morph targets with `instance:writeMorphWeights(buffer[, first])`, one float for each target from the position `first`.
int RenderWorld3DBinding::writeMorphWeights(lua_State* L) {
    const MeshInstance3D instance = lua::Userdata::check<MeshInstance3D>(L, 1);
    const std::span<float> values = lua::core::FloatBufferBinding::readRange(L, 2);
    RenderWorld3D& world = pushWorldOf(L, 1);
    world.setMorphWeights(instance, std::span<const float>(takeFloats(values, world.getMorphWeights(instance).size(), "morph weights")));
    return 0;
}

int RenderWorld3DBinding::getMaterials(lua_State* L) {
    const MeshInstance3D instance = lua::Userdata::check<MeshInstance3D>(L, 1);
    const RenderWorld3D& world = pushWorldOf(L, 1);
    const std::vector<Material3D>& materials = world.getMaterials(instance);
    lua_createtable(L, static_cast<int>(materials.size()), 0);
    for (std::size_t index = 0; index < materials.size(); ++index) {
        lua::Stack::push(L, materials[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int RenderWorld3DBinding::setMaterials(lua_State* L) {
    const MeshInstance3D instance = lua::Userdata::check<MeshInstance3D>(L, 1);
    std::vector<Material3D> materials = readMaterials(L, 3, "materials");
    RenderWorld3D& world = pushWorldOf(L, 1);
    world.setMaterials(instance, std::move(materials));
    return 0;
}

template <typename Handle, auto Contains> int RenderWorld3DBinding::getValid(lua_State* L) {
    const Handle handle = lua::Userdata::check<Handle>(L, 1);
    const RenderWorld3D& world = pushWorldOf(L, 1);
    lua_pushboolean(L, (world.*Contains)(handle) ? 1 : 0);
    return 1;
}

// Two userdata are the same instance or light when they hold one handle of one world.
template <typename Handle> int RenderWorld3DBinding::equal(lua_State* L) {
    const Handle* first = lua::Userdata::test<Handle>(L, 1);
    const Handle* second = lua::Userdata::test<Handle>(L, 2);
    if (first == nullptr || second == nullptr || *first != *second) {
        lua_pushboolean(L, 0);
        return 1;
    }

    lua::Userdata::pushField(L, 1, "world");
    lua::Userdata::pushField(L, 2, "world");
    lua_pushboolean(L, lua_rawequal(L, -1, -2));
    return 1;
}

template <auto Field> int RenderWorld3DBinding::getLightField(lua_State* L) {
    const LightInstance3D light = lua::Userdata::check<LightInstance3D>(L, 1);
    const RenderWorld3D& world = pushWorldOf(L, 1);
    lua::Stack::push(L, world.getLight(light).*Field);
    return 1;
}

// The other fields keep their values, and the new one takes the check of `addLight`.
template <auto Field> int RenderWorld3DBinding::setLightField(lua_State* L) {
    const LightInstance3D light = lua::Userdata::check<LightInstance3D>(L, 1);
    RenderWorld3D& world = pushWorldOf(L, 1);
    haylen::lighting3d::Light3D options = world.getLight(light);
    using Value = std::remove_cvref_t<decltype(options.*Field)>;
    options.*Field = lua::Stack::read<Value>(L, 3);
    world.setLight(light, options);
    return 0;
}

int RenderWorld3DBinding::getStandardIntensity(lua_State* L) {
    const LightInstance3D light = lua::Userdata::check<LightInstance3D>(L, 1);
    const RenderWorld3D& world = pushWorldOf(L, 1);
    lua::Stack::push(L, world.getLight(light).getStandardIntensity());
    return 1;
}

int RenderWorld3DBinding::getCookie(lua_State* L) {
    const LightInstance3D light = lua::Userdata::check<LightInstance3D>(L, 1);
    const haylen::graphics::Texture& cookie = pushWorldOf(L, 1).getLight(light).cookie;
    if (!cookie.isValid()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, cookie);
    return 1;
}

// Setting `nil` takes the cookie away, so the light shines freely.
int RenderWorld3DBinding::setCookie(lua_State* L) {
    const LightInstance3D light = lua::Userdata::check<LightInstance3D>(L, 1);
    RenderWorld3D& world = pushWorldOf(L, 1);
    haylen::lighting3d::Light3D options = world.getLight(light);
    options.cookie = lua_isnil(L, 3) ? haylen::graphics::Texture() : lua::Stack::read<haylen::graphics::Texture>(L, 3);
    world.setLight(light, options);
    return 0;
}

template <auto Field> int RenderWorld3DBinding::getOccluderField(lua_State* L) {
    const OccluderInstance3D occluder = lua::Userdata::check<OccluderInstance3D>(L, 1);
    const RenderWorld3D& world = pushWorldOf(L, 1);
    lua::Stack::push(L, world.getOccluder(occluder).*Field);
    return 1;
}

// The other fields keep their values, and the new one takes the check of `addOccluder`.
template <auto Field> int RenderWorld3DBinding::setOccluderField(lua_State* L) {
    const OccluderInstance3D occluder = lua::Userdata::check<OccluderInstance3D>(L, 1);
    RenderWorld3D& world = pushWorldOf(L, 1);
    RenderWorld3D::OccluderOptions options = world.getOccluder(occluder);
    using Value = std::remove_cvref_t<decltype(options.*Field)>;
    options.*Field = lua::Stack::read<Value>(L, 3);
    world.setOccluder(occluder, options);
    return 0;
}

int RenderWorld3DBinding::getOccluderMesh(lua_State* L) {
    const OccluderInstance3D occluder = lua::Userdata::check<OccluderInstance3D>(L, 1);
    const std::shared_ptr<const OccluderMesh3D>& mesh = pushWorldOf(L, 1).getOccluder(occluder).mesh;
    if (!mesh) {
        lua_pushnil(L);
        return 1;
    }

    lua::Userdata::emplace<const OccluderMesh3D>(L, mesh);
    return 1;
}

int RenderWorld3DBinding::setOccluderMesh(lua_State* L) {
    const OccluderInstance3D occluder = lua::Userdata::check<OccluderInstance3D>(L, 1);
    RenderWorld3D& world = pushWorldOf(L, 1);
    RenderWorld3D::OccluderOptions options = world.getOccluder(occluder);
    options.mesh = lua_isnil(L, 3) ? nullptr : readOccluderMesh(L, 3);
    world.setOccluder(occluder, options);
    return 0;
}

std::shared_ptr<const OccluderMesh3D> RenderWorld3DBinding::readOccluderMesh(lua_State* L, int index) {
    return lua::Userdata::checkShared<const OccluderMesh3D>(L, index);
}

void RenderWorld3DBinding::install(lua_State* L) {
    lua::RayWorlds3D::add<RenderWorld3D, Segments>(L);
    lua::ClassBuilder<RenderWorld3D>(L).function("add", &lua::Binding::native<&add>).function("remove", &lua::Binding::native<&remove>).function("teleport", &lua::Binding::native<&teleport>).function("raycast", &lua::Binding::native<&raycast>).function("raycastAll", &lua::Binding::native<&raycastAll>).function("queryFrustum", &lua::Binding::native<&queryFrustum>).function("addSprite", &lua::Binding::native<&Sprite3DBinding::addSprite>).function("addText", &lua::Binding::native<&Text3DBinding::addText>).function("addGuiPanel", &lua::Binding::native<&GuiPanel3DBinding::addGuiPanel>).function("addCaptions", &lua::Binding::native<&Captions3DBinding::addCaptions>).function("addLines", &lua::Binding::native<&Lines3DBinding::addLines>).function("addVolume", &lua::Binding::native<&Volume3DBinding::addVolume>).function("addWater", &lua::Binding::native<&Water3DBinding::addWater>).function("addPointCloud", &lua::Binding::native<&PointCloud3DBinding::addPointCloud>).function("addPoints", &lua::Binding::native<&Points3DBinding::addPoints>).function("point", &lua::Binding::native<&point>).function("contains", &lua::Binding::native<&containsThing>).function("setTransforms", &lua::Binding::native<&setTransforms>).function("writeTransforms", &lua::Binding::native<&writeTransforms>).function("newInstanceList", &lua::Binding::native<&newInstanceList>).function("setBatch", &lua::Binding::native<&setBatch>).function("clearBatch", &lua::Binding::native<&clearBatch>).function("addDecal", &lua::Binding::native<&Decal3DBinding::addDecal>).function("removeDecal", &lua::Binding::native<&Decal3DBinding::removeDecal>).function("addReflectionProbe", &lua::Binding::native<&ReflectionProbe3DBinding::addReflectionProbe>).function("removeReflectionProbe", &lua::Binding::native<&ReflectionProbe3DBinding::removeReflectionProbe>).function("addFogVolume", &lua::Binding::native<&FogVolume3DBinding::addFogVolume>).function("removeFogVolume", &lua::Binding::native<&FogVolume3DBinding::removeFogVolume>).function("addLightProbeGrid", &lua::Binding::native<&LightProbeGrid3DBinding::addLightProbeGrid>).function("sampleLightProbes", &lua::Binding::native<&LightProbeGrid3DBinding::sampleLightProbes>).function("removeLightProbeGrid", &lua::Binding::native<&LightProbeGrid3DBinding::removeLightProbeGrid>).function("addLight", &lua::Binding::native<&addLight>).function("removeLight", &lua::Binding::native<&removeLight>).function("containsLight", &lua::Binding::native<&contains<LightInstance3D, &RenderWorld3D::containsLight>>).function("addOccluder", &lua::Binding::native<&addOccluder>).function("removeOccluder", &lua::Binding::native<&removeOccluder>).function("containsOccluder", &lua::Binding::native<&contains<OccluderInstance3D, &RenderWorld3D::containsOccluder>>).function("addLodGroup", &lua::Binding::native<&LodGroup3DBinding::addLodGroup>).function("removeLodGroup", &lua::Binding::native<&LodGroup3DBinding::removeLodGroup>).function("requestSceneDepth", &lua::Binding::native<&requestSceneDepth>).function("containsLodGroup", &lua::Binding::native<&LodGroup3DBinding::containsLodGroup>).function("addClipGroup", &lua::Binding::native<&ClipGroup3DBinding::addClipGroup>).function("removeClipGroup", &lua::Binding::native<&ClipGroup3DBinding::removeClipGroup>).function("containsClipGroup", &lua::Binding::native<&ClipGroup3DBinding::containsClipGroup>).function("findClipGroup", &lua::Binding::native<&ClipGroup3DBinding::findClipGroup>).property("clipGroupCount", &lua::Binding::native<&ClipGroup3DBinding::getClipGroupCount>).property("lodGroupCount", &lua::Binding::native<&LodGroup3DBinding::getLodGroupCount>).property("size", &lua::Binding::native<&getSize>).property("lightCount", &lua::Binding::native<&getLightCount>).property("decalCount", &lua::Binding::native<&Decal3DBinding::getDecalCount>).property("reflectionProbeCount", &lua::Binding::native<&ReflectionProbe3DBinding::getReflectionProbeCount>).property("fogVolumeCount", &lua::Binding::native<&FogVolume3DBinding::getFogVolumeCount>).property("lightProbeGridCount", &lua::Binding::native<&LightProbeGrid3DBinding::getLightProbeGridCount>).property("occluderCount", &lua::Binding::native<&getOccluderCount>).property("origin", &lua::Binding::method<&RenderWorld3D::getOrigin>).property("time", &lua::Binding::native<&getTime>, &lua::Binding::native<&setTime>).property("timeScale", &lua::Binding::native<&getTimeScale>, &lua::Binding::native<&setTimeScale>).property("environment", &lua::Binding::native<&getEnvironment>, &lua::Binding::native<&setEnvironment>).property("fog", &lua::Binding::native<&getFog>, &lua::Binding::native<&setFog>).property("environmentRotation", &lua::Binding::native<&getEnvironmentRotation>, &lua::Binding::native<&setEnvironmentRotation>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<RenderWorld3D>>).install();
    lua::RegisteredObjects::add<RenderWorld3D>(L);
    lua::ClassBuilder<MeshInstance3D>(L).property("mesh", &lua::Binding::native<&getProperty<&RenderWorld3D::getMesh>>, &lua::Binding::native<&setProperty<&RenderWorld3D::setMesh, haylen::graphics3d::Mesh3D>>).property("materials", &lua::Binding::native<&getMaterials>, &lua::Binding::native<&setMaterials>).property("transform", &lua::Binding::native<&getProperty<&RenderWorld3D::getTransform>>, &lua::Binding::native<&setProperty<&RenderWorld3D::setTransform, haylen::math::Mat4>>).property("tint", &lua::Binding::native<&getProperty<&RenderWorld3D::getTint>>, &lua::Binding::native<&setProperty<&RenderWorld3D::setTint, haylen::math::Color>>).property("customData", &lua::Binding::native<&getProperty<&RenderWorld3D::getCustomData>>, &lua::Binding::native<&setProperty<&RenderWorld3D::setCustomData, haylen::math::Vec4>>).property("attributes", &lua::Binding::native<&getAttributes>, &lua::Binding::native<&setAttributes>).property("lightMapPlace", &lua::Binding::native<&getProperty<&RenderWorld3D::getLightMapPlace>>, &lua::Binding::native<&setProperty<&RenderWorld3D::setLightMapPlace, haylen::math::Vec4>>).property("layers", &lua::Binding::native<&getProperty<&RenderWorld3D::getLayers>>, &lua::Binding::native<&setProperty<&RenderWorld3D::setLayers, std::uint32_t>>).property("stencil", &lua::Binding::native<&getProperty<&RenderWorld3D::getStencil>>, &lua::Binding::native<&setProperty<&RenderWorld3D::setStencil, std::uint8_t>>).property("castsShadows", &lua::Binding::native<&getProperty<&RenderWorld3D::isCastingShadows>>, &lua::Binding::native<&setProperty<&RenderWorld3D::setCastsShadows, bool>>).property("receivesShadows", &lua::Binding::native<&getProperty<&RenderWorld3D::isReceivingShadows>>, &lua::Binding::native<&setProperty<&RenderWorld3D::setReceivesShadows, bool>>).property("culled", &lua::Binding::native<&getProperty<&RenderWorld3D::isCulled>>, &lua::Binding::native<&setProperty<&RenderWorld3D::setCulled, bool>>).property("shadowOnly", &lua::Binding::native<&getProperty<&RenderWorld3D::isShadowOnly>>, &lua::Binding::native<&setProperty<&RenderWorld3D::setShadowOnly, bool>>).property("visible", &lua::Binding::native<&getProperty<&RenderWorld3D::isVisible>>, &lua::Binding::native<&setProperty<&RenderWorld3D::setVisible, bool>>).property("awaitingPipelines", &lua::Binding::native<&getProperty<&RenderWorld3D::isAwaitingPipelines>>).property("bounds", &lua::Binding::native<&getProperty<&RenderWorld3D::getBounds>>).property("minDistance", &lua::Binding::native<&getMinDistance>, &lua::Binding::native<&setMinDistance>).property("maxDistance", &lua::Binding::native<&getMaxDistance>, &lua::Binding::native<&setMaxDistance>).property("lodBias", &lua::Binding::native<&getProperty<&RenderWorld3D::getLodBias>>, &lua::Binding::native<&setProperty<&RenderWorld3D::setLodBias, float>>).property("sortPoint", &lua::Binding::native<&getProperty<&RenderWorld3D::getSortPoint>>, &lua::Binding::native<&setProperty<&RenderWorld3D::setSortPoint, std::optional<haylen::math::Vec3>>>).property("lodGroup", &lua::Binding::native<&LodGroup3DBinding::getInstanceGroup>, &lua::Binding::native<&LodGroup3DBinding::setInstanceGroup>).property("lodGroupLevel", &lua::Binding::native<&LodGroup3DBinding::getInstanceLevel>, &lua::Binding::native<&LodGroup3DBinding::setInstanceLevel>).property("clipGroup", &lua::Binding::native<&ClipGroup3DBinding::getInstanceGroup>, &lua::Binding::native<&ClipGroup3DBinding::setInstanceGroup>).property("dualQuaternions", &lua::Binding::native<&getProperty<&RenderWorld3D::hasDualQuaternions>>, &lua::Binding::native<&setProperty<&RenderWorld3D::setDualQuaternions, bool>>).property("outline", &lua::Binding::native<&getOutline>, &lua::Binding::native<&setOutline>).property("splats", &lua::Binding::native<&getSplats>, &lua::Binding::native<&setSplats>).property("lodLevel", &lua::Binding::native<&getProperty<&RenderWorld3D::getLodLevel>>).property("batched", &lua::Binding::native<&getBatched>).property("batchSize", &lua::Binding::native<&getBatchSize>).property("valid", &lua::Binding::native<&getValid<MeshInstance3D, &RenderWorld3D::contains>>).property("morphWeights", &lua::Binding::native<&getMorphWeights>, &lua::Binding::native<&setMorphWeightList>).function("setPalette", &lua::Binding::native<&setPalette>).function("readPalette", &lua::Binding::native<&readPalette>).function("setPose", &lua::Binding::native<&setPose>).function("writeMorphWeights", &lua::Binding::native<&writeMorphWeights>).meta("__eq", &lua::Binding::native<&equal<MeshInstance3D>>).install();
    lua::ClassBuilder<LightInstance3D>(L).property("type", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::type>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::type>>).property("color", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::color>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::color>>).property("groundColor", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::groundColor>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::groundColor>>).property("temperature", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::temperature>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::temperature>>).property("intensity", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::intensity>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::intensity>>).property("intensityUnit", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::intensityUnit>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::intensityUnit>>).property("standardIntensity", &lua::Binding::native<&getStandardIntensity>).property("specular", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::specular>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::specular>>).property("fogIntensity", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::fogIntensity>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::fogIntensity>>).property("layers", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::layers>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::layers>>).property("position", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::position>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::position>>).property("direction", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::direction>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::direction>>).property("range", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::range>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::range>>).property("maxDistance", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::maxDistance>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::maxDistance>>).property("fadeDistance", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::fadeDistance>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::fadeDistance>>).property("innerConeAngle", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::innerConeAngle>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::innerConeAngle>>).property("outerConeAngle", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::outerConeAngle>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::outerConeAngle>>).property("castsShadows", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::castsShadows>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::castsShadows>>).property("shadowMethod", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::shadowMethod>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::shadowMethod>>).property("shadowPlane", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::shadowPlane>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::shadowPlane>>).property("shadowMapSize", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::shadowMapSize>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::shadowMapSize>>).property("shadowCascades", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::shadowCascades>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::shadowCascades>>).property("shadowDistance", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::shadowDistance>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::shadowDistance>>).property("shadowCascadeSplit", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::shadowCascadeSplit>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::shadowCascadeSplit>>).property("shadowCascadeBlend", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::shadowCascadeBlend>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::shadowCascadeBlend>>).property("shadowDistanceFade", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::shadowDistanceFade>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::shadowDistanceFade>>).property("shadowBias", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::shadowBias>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::shadowBias>>).property("shadowNormalBias", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::shadowNormalBias>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::shadowNormalBias>>).property("shadowFilter", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::shadowFilter>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::shadowFilter>>).property("sourceRadius", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::sourceRadius>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::sourceRadius>>).property("sourceAngle", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::sourceAngle>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::sourceAngle>>).property("skyBody", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::skyBody>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::skyBody>>).property("shadowBlur", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::shadowBlur>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::shadowBlur>>).property("shadowLeakReduction", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::shadowLeakReduction>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::shadowLeakReduction>>).property("shadowIntensity", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::shadowIntensity>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::shadowIntensity>>).property("shadowMask", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::shadowMask>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::shadowMask>>).property("contactShadows", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::contactShadows>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::contactShadows>>).property("lensFlare", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::lensFlare>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::lensFlare>>).property("lightShafts", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::lightShafts>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::lightShafts>>).property("size", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::size>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::size>>).property("widthAxis", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::widthAxis>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::widthAxis>>).property("profile", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::profile>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::profile>>).property("cookie", &lua::Binding::native<&getCookie>, &lua::Binding::native<&setCookie>).property("visible", &lua::Binding::native<&getLightField<&haylen::lighting3d::Light3D::visible>>, &lua::Binding::native<&setLightField<&haylen::lighting3d::Light3D::visible>>).property("valid", &lua::Binding::native<&getValid<LightInstance3D, &RenderWorld3D::containsLight>>).meta("__eq", &lua::Binding::native<&equal<LightInstance3D>>).install();
    lua::ClassBuilder<OccluderInstance3D>(L).property("transform", &lua::Binding::native<&getOccluderField<&RenderWorld3D::OccluderOptions::transform>>, &lua::Binding::native<&setOccluderField<&RenderWorld3D::OccluderOptions::transform>>).property("size", &lua::Binding::native<&getOccluderField<&RenderWorld3D::OccluderOptions::size>>, &lua::Binding::native<&setOccluderField<&RenderWorld3D::OccluderOptions::size>>).property("mesh", &lua::Binding::native<&getOccluderMesh>, &lua::Binding::native<&setOccluderMesh>).property("layers", &lua::Binding::native<&getOccluderField<&RenderWorld3D::OccluderOptions::layers>>, &lua::Binding::native<&setOccluderField<&RenderWorld3D::OccluderOptions::layers>>).property("valid", &lua::Binding::native<&getValid<OccluderInstance3D, &RenderWorld3D::containsOccluder>>).meta("__eq", &lua::Binding::native<&equal<OccluderInstance3D>>).install();
    Decal3DBinding::install(L);
    LightProbeGrid3DBinding::install(L);
    FogVolume3DBinding::install(L);
    ReflectionProbe3DBinding::install(L);
    LodGroup3DBinding::install(L);
    ClipGroup3DBinding::install(L);
    InstanceList3D::install(L);
}

} // namespace haylen::lua::graphics3d
