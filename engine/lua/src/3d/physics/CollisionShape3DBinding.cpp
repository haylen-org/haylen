#include "3d/physics/CollisionShape3DBinding.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <span>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "3d/gltf/Gltf3DBinding.hpp"
#include "3d/physics/Physics3DBinding.hpp"
#include "3d/spatial/MeshBvh3DBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Cancellation.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::physics3d {

using haylen::physics3d::CollisionShape3D;

void CollisionShape3DBinding::push(lua_State* L, std::shared_ptr<const CollisionShape3D> shape) {
    lua::Userdata::emplace<const CollisionShape3D>(L, std::move(shape));
}

const std::shared_ptr<const CollisionShape3D>& CollisionShape3DBinding::check(lua_State* L, int index) {
    return lua::Userdata::checkShared<const CollisionShape3D>(L, index);
}

template <typename Geometry> CollisionShape3D::Settings CollisionShape3DBinding::readSettings(lua_State* L, int options, Geometry geometry, std::span<const std::string_view> extra) {
    CollisionShape3D::Settings settings;
    if (!lua_isnoneornil(L, options)) {
        luaL_checktype(L, options, LUA_TTABLE);
        constexpr bool rounded = requires { geometry.convexRadius; };
        const std::span<const std::string_view> own = rounded ? std::span<const std::string_view>(kRoundedFields) : std::span<const std::string_view>(kDensityFields);
        const lua::Options fields(L, options, {own, Physics3DBinding::kBackendFields, extra});
        if constexpr (rounded) {
            fields.read("convexRadius", geometry.convexRadius);
        }

        fields.read("density", settings.density);
    }

    settings.geometry = std::move(geometry);
    return settings;
}

int CollisionShape3DBinding::make(lua_State* L, const CollisionShape3D::Settings& settings, const std::shared_ptr<haylen::physics3d::Backend3D>& backend) {
    push(L, backend->createShape(settings));
    return 1;
}

// A shape that fails to build rejects the promise with the sentence that says why.
int CollisionShape3DBinding::makeAsync(lua_State* L, CollisionShape3D::Settings settings, int options, std::string_view function) {
    const std::shared_ptr<haylen::physics3d::Backend3D> backend = Physics3DBinding::readBackend(L, options);
    lua::Cancellation::check(L, options);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    // clang-format off
    engine.getService<haylen::physics3d::Physics3DPlugin>().createShapeAsync(std::move(settings), *backend, [promise](haylen::core::Result<std::shared_ptr<const CollisionShape3D>> result) {
        promise.settle(std::move(result), [](lua_State* state, const std::shared_ptr<const CollisionShape3D>& shape) { push(state, shape); });
    });
    // clang-format on
    promise.tie(L, options, function);
    promise.push(L);
    return 1;
}

// Makes a sphere with `newSphere(radius[, {density, backend}])`.
int CollisionShape3DBinding::newSphere(lua_State* L) {
    const CollisionShape3D::Settings settings = readSettings(L, 2, CollisionShape3D::Sphere{.radius = lua::Stack::read<float>(L, 1)});
    return make(L, settings, Physics3DBinding::readBackend(L, 2));
}

// Makes a box with `newBox(size[, {density, convexRadius, backend}])`, whose size is its full width, height and depth.
int CollisionShape3DBinding::newBox(lua_State* L) {
    const CollisionShape3D::Settings settings = readSettings(L, 2, CollisionShape3D::Box{.size = lua::Stack::read<haylen::math::Vec3>(L, 1)});
    return make(L, settings, Physics3DBinding::readBackend(L, 2));
}

// Makes a capsule standing along `y` with `newCapsule(height, radius[, {density, backend}])`.
int CollisionShape3DBinding::newCapsule(lua_State* L) {
    const CollisionShape3D::Settings settings = readSettings(L, 3, CollisionShape3D::Capsule{.height = lua::Stack::read<float>(L, 1), .radius = lua::Stack::read<float>(L, 2)});
    return make(L, settings, Physics3DBinding::readBackend(L, 3));
}

// Makes a tapered capsule with `newTaperedCapsule(height, topRadius, bottomRadius[, {density, backend}])`.
int CollisionShape3DBinding::newTaperedCapsule(lua_State* L) {
    const CollisionShape3D::Settings settings = readSettings(L, 4, CollisionShape3D::TaperedCapsule{.height = lua::Stack::read<float>(L, 1), .topRadius = lua::Stack::read<float>(L, 2), .bottomRadius = lua::Stack::read<float>(L, 3)});
    return make(L, settings, Physics3DBinding::readBackend(L, 4));
}

// Makes a cylinder standing along `y` with `newCylinder(height, radius[, {density, convexRadius, backend}])`.
int CollisionShape3DBinding::newCylinder(lua_State* L) {
    const CollisionShape3D::Settings settings = readSettings(L, 3, CollisionShape3D::Cylinder{.height = lua::Stack::read<float>(L, 1), .radius = lua::Stack::read<float>(L, 2)});
    return make(L, settings, Physics3DBinding::readBackend(L, 3));
}

// Makes a tapered cylinder with `newTaperedCylinder(height, topRadius, bottomRadius[, {density, convexRadius, backend}])`.
int CollisionShape3DBinding::newTaperedCylinder(lua_State* L) {
    const CollisionShape3D::Settings settings = readSettings(L, 4, CollisionShape3D::TaperedCylinder{.height = lua::Stack::read<float>(L, 1), .topRadius = lua::Stack::read<float>(L, 2), .bottomRadius = lua::Stack::read<float>(L, 3)});
    return make(L, settings, Physics3DBinding::readBackend(L, 4));
}

std::size_t CollisionShape3DBinding::readGltfNode(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    lua_getfield(L, index, "index");
    int whole = 0;
    const lua_Integer node = lua_tointegerx(L, -1, &whole);
    lua_pop(L, 1);
    luaL_argcheck(L, whole != 0 && node >= 0, index, "a node table of the glTF document expected");
    return static_cast<std::size_t>(node);
}

int CollisionShape3DBinding::findHullOptions(lua_State* L) {
    return lua::Userdata::test<haylen::gltf::GltfDocument3D>(L, 1) != nullptr ? 3 : 2;
}

// Takes the points of a float buffer of three numbers for each point or a list of `Vec3` values, or the mesh of a node of a glTF document.
CollisionShape3D::Settings CollisionShape3DBinding::readHull(lua_State* L, std::span<const std::string_view> extra) {
    const int options = findHullOptions(L);
    if (const haylen::gltf::GltfDocument3D* document = lua::Userdata::test<haylen::gltf::GltfDocument3D>(L, 1)) {
        return readSettings(L, options, CollisionShape3D::ConvexHull::fromGltf(*document, readGltfNode(L, 2)), extra);
    }

    const std::vector<float> positions = lua::spatial3d::MeshBvh3DBinding::readPositions(L, 1);
    if (positions.size() % 3 != 0) {
        throw std::invalid_argument("The points of a convex hull take three numbers for each point.");
    }

    CollisionShape3D::ConvexHull hull;
    hull.points.reserve(positions.size() / 3);
    for (std::size_t base = 0; base < positions.size(); base += 3) {
        hull.points.push_back({positions[base], positions[base + 1], positions[base + 2]});
    }

    return readSettings(L, options, std::move(hull), extra);
}

// Makes the hull of the points with `newConvexHull(points[, {density, convexRadius, backend}])` or `newConvexHull(document, node[, {density, convexRadius, backend}])`.
int CollisionShape3DBinding::newConvexHull(lua_State* L) {
    const CollisionShape3D::Settings settings = readHull(L, {});
    return make(L, settings, Physics3DBinding::readBackend(L, findHullOptions(L)));
}

int CollisionShape3DBinding::newConvexHullAsync(lua_State* L) {
    return makeAsync(L, readHull(L, lua::Promise::kTieOptions), findHullOptions(L), "physics3d.newConvexHullAsync");
}

// The options of `newMesh` and `newMeshAsync` follow a `MeshBvh3D` at index 2, and the node of a glTF document or the optional indices at index 3.
int CollisionShape3DBinding::findMeshOptions(lua_State* L) {
    return lua::Userdata::test<lua::spatial3d::ScriptedMeshBvh3D>(L, 1) != nullptr ? 2 : 3;
}

// Takes a `MeshBvh3D`, a glTF document and one of its nodes, or the positions and the optional indices that `newMeshBvh` takes, followed by options without a density, since a mesh has no mass, where `extra` names the keys the options may hold besides the backend.
CollisionShape3D::Settings CollisionShape3DBinding::readMesh(lua_State* L, std::span<const std::string_view> extra) {
    const int options = findMeshOptions(L);
    if (!lua_isnoneornil(L, options)) {
        luaL_checktype(L, options, LUA_TTABLE);
        lua::Table::checkFields(L, options, {Physics3DBinding::kBackendFields, extra});
    }

    if (const lua::spatial3d::ScriptedMeshBvh3D* scripted = lua::Userdata::test<lua::spatial3d::ScriptedMeshBvh3D>(L, 1)) {
        return {.geometry = CollisionShape3D::Mesh::fromBvh(scripted->mesh)};
    }

    if (const haylen::gltf::GltfDocument3D* document = lua::Userdata::test<haylen::gltf::GltfDocument3D>(L, 1)) {
        return {.geometry = CollisionShape3D::Mesh::fromGltf(*document, readGltfNode(L, 2))};
    }

    CollisionShape3D::Mesh mesh;
    mesh.positions = lua::spatial3d::MeshBvh3DBinding::readPositions(L, 1);
    mesh.indices = lua::spatial3d::MeshBvh3DBinding::readIndices(L, 2, mesh.positions.size() / 3);
    return {.geometry = std::move(mesh)};
}

// Makes a triangle mesh with `newMesh(positions[, indices][, {backend}])`, `newMesh(meshBvh[, {backend}])` or `newMesh(document, node[, {backend}])`.
int CollisionShape3DBinding::newMesh(lua_State* L) {
    const CollisionShape3D::Settings settings = readMesh(L, {});
    return make(L, settings, Physics3DBinding::readBackend(L, findMeshOptions(L)));
}

int CollisionShape3DBinding::newMeshAsync(lua_State* L) {
    return makeAsync(L, readMesh(L, lua::Promise::kTieOptions), findMeshOptions(L), "physics3d.newMeshAsync");
}

std::vector<float> CollisionShape3DBinding::readHeights(lua_State* L, int index) {
    if (const haylen::core::FloatBuffer* buffer = lua::Userdata::test<haylen::core::FloatBuffer>(L, index)) {
        const std::span<const float> values = buffer->getValues();
        return {values.begin(), values.end()};
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const auto count = static_cast<std::size_t>(lua_rawlen(L, index));
    std::vector<float> heights;
    heights.reserve(count);
    for (std::size_t item = 1; item <= count; ++item) {
        lua_rawgeti(L, index, static_cast<lua_Integer>(item));
        int number = 0;
        const lua_Number height = lua_tonumberx(L, -1, &number);
        lua_pop(L, 1);
        if (number == 0) {
            throw std::invalid_argument(std::format("Item {} of the heights of a heightfield must be a number.", item));
        }

        heights.push_back(static_cast<float>(height));
    }

    return heights;
}

std::vector<std::uint32_t> CollisionShape3DBinding::readHoles(lua_State* L, int index, std::size_t samples) {
    luaL_checktype(L, index, LUA_TTABLE);
    const auto count = static_cast<std::size_t>(lua_rawlen(L, index));
    std::vector<std::uint32_t> holes;
    holes.reserve(count);
    for (std::size_t item = 1; item <= count; ++item) {
        lua_rawgeti(L, index, static_cast<lua_Integer>(item));
        int whole = 0;
        const lua_Integer sample = lua_tointegerx(L, -1, &whole);
        lua_pop(L, 1);
        if (whole == 0 || sample < 1 || static_cast<std::uint64_t>(sample) > samples) {
            throw std::invalid_argument(std::format("Item {} of the holes of a heightfield must name a sample from 1 to {}.", item, samples));
        }

        holes.push_back(static_cast<std::uint32_t>(sample - 1));
    }

    return holes;
}

CollisionShape3D::HeightField CollisionShape3DBinding::readHeightField(lua_State* L, std::initializer_list<lua::Table::FieldNames> extra) {
    CollisionShape3D::HeightField field;
    field.heights = readHeights(L, 1);
    field.sampleCount = lua::Stack::read<int>(L, 2);
    if (lua_isnoneornil(L, 3)) {
        return field;
    }

    luaL_checktype(L, 3, LUA_TTABLE);
    std::vector<lua::Table::FieldNames> accepted(extra);
    accepted.emplace_back(kHeightFieldFields);
    const lua::Options fields(L, 3, accepted);
    fields.read("scale", field.scale);
    fields.read("offset", field.offset);
    if (lua_getfield(L, 3, "holes") != LUA_TNIL) {
        field.holes = readHoles(L, lua_gettop(L), field.heights.size());
    }

    lua_pop(L, 1);
    return field;
}

// Makes a terrain with `newHeightField(heights, sampleCount[, {scale, offset, holes, backend}])`, whose heights fill `sampleCount` rows of `sampleCount` samples along `x`, from a float buffer or a list of numbers, and whose holes list the samples without collision.
int CollisionShape3DBinding::newHeightField(lua_State* L) {
    const CollisionShape3D::Settings settings{.geometry = readHeightField(L, {Physics3DBinding::kBackendFields})};
    return make(L, settings, Physics3DBinding::readBackend(L, 3));
}

int CollisionShape3DBinding::newHeightFieldAsync(lua_State* L) {
    return makeAsync(L, {.geometry = readHeightField(L, {Physics3DBinding::kBackendFields, lua::Promise::kTieOptions})}, 3, "physics3d.newHeightFieldAsync");
}

// Makes the half space under a plane with `newPlane(normal, distance[, {halfExtent, backend}])`, where `distance` is how far the plane lies from the origin along its normal.
int CollisionShape3DBinding::newPlane(lua_State* L) {
    CollisionShape3D::Plane plane{.normal = lua::Stack::read<haylen::math::Vec3>(L, 1), .distance = lua::Stack::read<float>(L, 2)};
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        const lua::Options fields(L, 3, {kPlaneFields, Physics3DBinding::kBackendFields});
        fields.read("halfExtent", plane.halfExtent);
    }

    return make(L, {.geometry = plane}, Physics3DBinding::readBackend(L, 3));
}

std::vector<CollisionShape3D::Child> CollisionShape3DBinding::readChildren(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const auto count = static_cast<std::size_t>(lua_rawlen(L, index));
    std::vector<CollisionShape3D::Child> children;
    children.reserve(count);
    for (std::size_t item = 1; item <= count; ++item) {
        lua_rawgeti(L, index, static_cast<lua_Integer>(item));
        lua::Table::requireItemType(L, "children", static_cast<lua_Integer>(item), LUA_TTABLE);
        const int entry = lua_gettop(L);
        const lua::Options fields(L, entry, {kChildFields});
        CollisionShape3D::Child child;
        lua_getfield(L, entry, "shape");
        child.shape = check(L, -1);
        lua_pop(L, 1);
        fields.read("position", child.position);
        fields.read("rotation", child.rotation);
        lua_pop(L, 1);
        children.push_back(std::move(child));
    }

    return children;
}

// Makes a compound with `newCompound(children[, {mutable, backend}])`, whose children are tables `{shape, position, rotation}`, with the backend that `backend` names, or else the backend of its first child, or else the selected backend. A mutable compound gives each body that takes it a copy whose children the body changes.
int CollisionShape3DBinding::newCompound(lua_State* L) {
    std::vector<CollisionShape3D::Child> children = readChildren(L, 1);
    bool isMutable = false;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kCompoundFields, Physics3DBinding::kBackendFields});
        fields.read("mutable", isMutable);
    }

    const std::shared_ptr<haylen::physics3d::Backend3D> backend = children.empty() ? Physics3DBinding::readBackend(L, 2) : Physics3DBinding::readBackend(L, 2, Physics3DBinding::findBackend(L, children.front().shape->getBackendName()));
    if (isMutable) {
        return make(L, {.geometry = CollisionShape3D::MutableCompound{.children = std::move(children)}}, backend);
    }

    return make(L, {.geometry = CollisionShape3D::StaticCompound{.children = std::move(children)}}, backend);
}

// Scales a shape with `newScaled(shape, scale)`, whose scale is a `Vec3` or one number for every axis, with the backend of the shape.
int CollisionShape3DBinding::newScaled(lua_State* L) {
    const std::shared_ptr<const CollisionShape3D>& shape = check(L, 1);
    haylen::math::Vec3 scale{};
    if (lua_type(L, 2) == LUA_TNUMBER) {
        const float uniform = lua::Stack::read<float>(L, 2);
        scale = {uniform, uniform, uniform};
    } else {
        scale = lua::Stack::read<haylen::math::Vec3>(L, 2);
    }

    return make(L, {.geometry = CollisionShape3D::Scaled{.shape = shape, .scale = scale}}, Physics3DBinding::findBackend(L, shape->getBackendName()));
}

// Moves the center of mass of a shape with `newOffsetCenterOfMass(shape, offset)`, with the backend of the shape.
int CollisionShape3DBinding::newOffsetCenterOfMass(lua_State* L) {
    const std::shared_ptr<const CollisionShape3D>& shape = check(L, 1);
    return make(L, {.geometry = CollisionShape3D::OffsetCenterOfMass{.shape = shape, .offset = lua::Stack::read<haylen::math::Vec3>(L, 2)}}, Physics3DBinding::findBackend(L, shape->getBackendName()));
}

int CollisionShape3DBinding::getKind(lua_State* L) {
    lua::Stack::push(L, check(L, 1)->getKind());
    return 1;
}

int CollisionShape3DBinding::getBackend(lua_State* L) {
    lua::Stack::push(L, check(L, 1)->getBackendName());
    return 1;
}

int CollisionShape3DBinding::getBounds(lua_State* L) {
    lua::Stack::push(L, check(L, 1)->getBounds());
    return 1;
}

int CollisionShape3DBinding::getCenterOfMass(lua_State* L) {
    lua::Stack::push(L, check(L, 1)->getCenterOfMass());
    return 1;
}

// Returns the triangles of the surface of the shape with `shape:triangles()`, as a float buffer of nine numbers for each triangle, the three corners in the space of the shape.
int CollisionShape3DBinding::readTriangles(lua_State* L) {
    pushPoints(L, check(L, 1)->getTriangles());
    return 1;
}

template <typename T> void CollisionShape3DBinding::setField(lua_State* L, const char* name, const T& value) {
    lua::Stack::push(L, value);
    lua_setfield(L, -2, name);
}

void CollisionShape3DBinding::pushFloats(lua_State* L, std::span<const float> values) {
    auto buffer = std::make_shared<haylen::core::FloatBuffer>(values.size());
    std::ranges::copy(values, buffer->getValues().begin());
    lua::Userdata::emplace<haylen::core::FloatBuffer>(L, std::move(buffer));
}

void CollisionShape3DBinding::pushPoints(lua_State* L, const std::vector<haylen::math::Vec3>& points) {
    auto buffer = std::make_shared<haylen::core::FloatBuffer>(points.size() * 3);
    const std::span<float> values = buffer->getValues();
    for (std::size_t point = 0; point < points.size(); ++point) {
        values[point * 3] = points[point].x;
        values[point * 3 + 1] = points[point].y;
        values[point * 3 + 2] = points[point].z;
    }

    lua::Userdata::emplace<haylen::core::FloatBuffer>(L, std::move(buffer));
}

void CollisionShape3DBinding::pushChildren(lua_State* L, const std::vector<CollisionShape3D::Child>& children) {
    lua_createtable(L, static_cast<int>(children.size()), 0);
    for (std::size_t item = 0; item < children.size(); ++item) {
        const CollisionShape3D::Child& child = children[item];
        lua_createtable(L, 0, 3);
        push(L, child.shape);
        lua_setfield(L, -2, "shape");
        setField(L, "position", child.position);
        setField(L, "rotation", child.rotation);
        lua_rawseti(L, -2, static_cast<lua_Integer>(item + 1));
    }
}

// The holes of a heightfield count their samples from one, as `newHeightField` takes them.
void CollisionShape3DBinding::pushHeightField(lua_State* L, const CollisionShape3D::HeightField& field) {
    pushFloats(L, field.heights);
    lua_setfield(L, -2, "heights");
    setField(L, "sampleCount", field.sampleCount);
    setField(L, "scale", field.scale);
    setField(L, "offset", field.offset);
    lua_createtable(L, static_cast<int>(field.holes.size()), 0);
    for (std::size_t item = 0; item < field.holes.size(); ++item) {
        lua_pushinteger(L, static_cast<lua_Integer>(field.holes[item]) + 1);
        lua_rawseti(L, -2, static_cast<lua_Integer>(item + 1));
    }

    lua_setfield(L, -2, "holes");
}

// Returns the geometry of the shape as the physics holds it with `shape:geometry()`, a table with the fields that the function that makes its kind takes, such as `{size, convexRadius}` for a box, with the points of a hull, the triangles of a mesh and the heights of a heightfield as float buffers.
int CollisionShape3DBinding::readGeometry(lua_State* L) {
    const CollisionShape3D::Geometry geometry = check(L, 1)->getGeometry();
    lua_newtable(L);
    // clang-format off
    std::visit([L](const auto& shape) {
        using Alternative = std::decay_t<decltype(shape)>;
        if constexpr (requires { shape.radius; }) {
            setField(L, "radius", shape.radius);
        }
        if constexpr (requires { shape.height; }) {
            setField(L, "height", shape.height);
        }
        if constexpr (requires { shape.topRadius; }) {
            setField(L, "topRadius", shape.topRadius);
            setField(L, "bottomRadius", shape.bottomRadius);
        }
        if constexpr (std::is_same_v<Alternative, CollisionShape3D::Box>) {
            setField(L, "size", shape.size);
        }
        if constexpr (std::is_same_v<Alternative, CollisionShape3D::ConvexHull>) {
            pushPoints(L, shape.points);
            lua_setfield(L, -2, "points");
            setField(L, "convexRadius", shape.convexRadius);
        } else if constexpr (requires { shape.convexRadius; }) {
            setField(L, "convexRadius", shape.convexRadius);
        }
        if constexpr (std::is_same_v<Alternative, CollisionShape3D::Mesh>) {
            pushFloats(L, shape.positions);
            lua_setfield(L, -2, "positions");
        }
        if constexpr (std::is_same_v<Alternative, CollisionShape3D::HeightField>) {
            pushHeightField(L, shape);
        }
        if constexpr (std::is_same_v<Alternative, CollisionShape3D::Plane>) {
            setField(L, "normal", shape.normal);
            setField(L, "distance", shape.distance);
            setField(L, "halfExtent", shape.halfExtent);
        }
        if constexpr (requires { shape.children; }) {
            pushChildren(L, shape.children);
            lua_setfield(L, -2, "children");
        }
        if constexpr (requires { shape.shape; }) {
            push(L, shape.shape);
            lua_setfield(L, -2, "shape");
        }
        if constexpr (std::is_same_v<Alternative, CollisionShape3D::Scaled>) {
            setField(L, "scale", shape.scale);
        }
        if constexpr (std::is_same_v<Alternative, CollisionShape3D::OffsetCenterOfMass>) {
            setField(L, "offset", shape.offset);
        }
    }, geometry);
    // clang-format on
    return 1;
}

int CollisionShape3DBinding::getVolume(lua_State* L) {
    lua::Stack::push(L, check(L, 1)->getVolume());
    return 1;
}

int CollisionShape3DBinding::getMass(lua_State* L) {
    lua::Stack::push(L, check(L, 1)->getMass());
    return 1;
}

int CollisionShape3DBinding::isSolid(lua_State* L) {
    lua::Stack::push(L, check(L, 1)->isSolid());
    return 1;
}

void CollisionShape3DBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newSphere", &lua::Binding::native<&newSphere>},
        {"newBox", &lua::Binding::native<&newBox>},
        {"newCapsule", &lua::Binding::native<&newCapsule>},
        {"newTaperedCapsule", &lua::Binding::native<&newTaperedCapsule>},
        {"newCylinder", &lua::Binding::native<&newCylinder>},
        {"newTaperedCylinder", &lua::Binding::native<&newTaperedCylinder>},
        {"newConvexHull", &lua::Binding::native<&newConvexHull>},
        {"newConvexHullAsync", &lua::Binding::native<&newConvexHullAsync>},
        {"newMesh", &lua::Binding::native<&newMesh>},
        {"newMeshAsync", &lua::Binding::native<&newMeshAsync>},
        {"newHeightField", &lua::Binding::native<&newHeightField>},
        {"newHeightFieldAsync", &lua::Binding::native<&newHeightFieldAsync>},
        {"newPlane", &lua::Binding::native<&newPlane>},
        {"newCompound", &lua::Binding::native<&newCompound>},
        {"newScaled", &lua::Binding::native<&newScaled>},
        {"newOffsetCenterOfMass", &lua::Binding::native<&newOffsetCenterOfMass>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

void CollisionShape3DBinding::install(lua_State* L) {
    lua::ClassBuilder<const CollisionShape3D>(L).property("kind", &lua::Binding::native<&getKind>).property("backend", &lua::Binding::native<&getBackend>).property("bounds", &lua::Binding::native<&getBounds>).property("centerOfMass", &lua::Binding::native<&getCenterOfMass>).property("volume", &lua::Binding::native<&getVolume>).property("mass", &lua::Binding::native<&getMass>).property("solid", &lua::Binding::native<&isSolid>).function("triangles", &lua::Binding::native<&readTriangles>).function("geometry", &lua::Binding::native<&readGeometry>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<const CollisionShape3D>>).install();
}

} // namespace haylen::lua::physics3d
