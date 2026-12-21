#include "3d/physics/SoftBody3DBinding.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/physics/BodyBinding.hpp"
#include "3d/physics/Physics3DBinding.hpp"
#include "3d/physics/WorldBinding.hpp"
#include "3d/spatial/MeshBvhBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Box3D.hpp"

namespace haylen::lua::physics3d {

using haylen::physics3d::SoftBody3D;
using haylen::physics3d::SoftBodyShape3D;

void SoftBody3DBinding::pushShape(lua_State* L, std::shared_ptr<const SoftBodyShape3D> shape) {
    lua::Userdata::emplace<const SoftBodyShape3D>(L, std::move(shape));
}

const std::shared_ptr<const SoftBodyShape3D>& SoftBody3DBinding::checkShape(lua_State* L, int index) {
    return lua::Userdata::checkShared<const SoftBodyShape3D>(L, index);
}

ScriptedSoftBody3D& SoftBody3DBinding::checkScripted(lua_State* L, int index) {
    ScriptedSoftBody3D& scripted = lua::Userdata::check<ScriptedSoftBody3D>(L, index);
    if (scripted.world->isDestroyed()) {
        luaL_error(L, "The 3D physics world of the soft body was destroyed.");
    }

    if (!scripted.softBody.isValid()) {
        luaL_error(L, "The 3D soft body was destroyed.");
    }

    return scripted;
}

SoftBody3D& SoftBody3DBinding::check(lua_State* L, int index) {
    return checkScripted(L, index).softBody;
}

void SoftBody3DBinding::readTemplate(lua_State* L, int index, SoftBodyShape3D::Settings& settings) {
    lua::Table::readField(L, index, "mass", settings.mass);
    lua::Table::readField(L, index, "stretchCompliance", settings.stretchCompliance);
    lua::Table::readField(L, index, "shearCompliance", settings.shearCompliance);
    lua::Table::readField(L, index, "bend", settings.bend);
    lua::Table::readField(L, index, "bendCompliance", settings.bendCompliance);
    lua::Table::readField(L, index, "volumeCompliance", settings.volumeCompliance);
    lua::Table::readField(L, index, "tether", settings.tether);
    lua::Table::readField(L, index, "tetherStretch", settings.tetherStretch);
}

std::uint32_t SoftBody3DBinding::readVertex(lua_State* L, int index) {
    int whole = 0;
    const lua_Integer vertex = lua_tointegerx(L, index, &whole);
    luaL_argcheck(L, whole != 0 && vertex >= 1 && vertex <= static_cast<lua_Integer>(SoftBodyShape3D::kMaxVertices), index, "a vertex as a whole number from 1 on expected");
    return static_cast<std::uint32_t>(vertex - 1);
}

void SoftBody3DBinding::readVertices(lua_State* L, int index, std::string_view what, std::vector<std::uint32_t>& vertices) {
    vertices.clear();
    if (lua_type(L, index) != LUA_TTABLE) {
        throw std::invalid_argument(std::format("The {} of a 3D soft body are a list of vertices, whole numbers from 1 on.", what));
    }

    const auto count = static_cast<lua_Integer>(lua_rawlen(L, index));
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_rawgeti(L, index, item);
        int whole = 0;
        const lua_Integer vertex = lua_tointegerx(L, -1, &whole);
        lua_pop(L, 1);
        if (whole == 0 || vertex < 1 || vertex > static_cast<lua_Integer>(SoftBodyShape3D::kMaxVertices)) {
            throw std::invalid_argument(std::format("Item {} of the {} of a 3D soft body must name a vertex as a whole number from 1 on.", item, what));
        }

        vertices.push_back(static_cast<std::uint32_t>(vertex - 1));
    }
}

void SoftBody3DBinding::readSkinned(lua_State* L, int index, SoftBodyShape3D::Settings& settings) {
    luaL_checktype(L, index, LUA_TTABLE);
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, index));
    std::vector<std::uint32_t> joints;
    std::vector<float> weights;
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_rawgeti(L, index, item);
        const int entry = lua_gettop(L);
        lua::Table::requireItemType(L, "skinned", item, LUA_TTABLE);
        lua::Table::checkFields(L, entry, {kSkinnedFields});
        SoftBodyShape3D::SkinnedVertex skinned;
        lua_getfield(L, entry, "vertex");
        skinned.vertex = readVertex(L, -1);
        lua_pop(L, 1);
        lua_getfield(L, entry, "joints");
        readVertices(L, lua_gettop(L), "joints of a skinned vertex", joints);
        lua_pop(L, 1);
        lua_getfield(L, entry, "weights");
        lua::core::FloatBufferBinding::readNumbers(L, lua_gettop(L), "weights of a skinned vertex", weights);
        lua_pop(L, 1);
        if (joints.size() != weights.size() || joints.size() > skinned.weights.size()) {
            throw std::invalid_argument(std::format("A skinned vertex of a 3D soft body names up to {} joints, with a weight for each joint.", skinned.weights.size()));
        }

        for (std::size_t joint = 0; joint < joints.size(); ++joint) {
            skinned.weights[joint] = {.joint = joints[joint], .weight = weights[joint]};
        }

        lua::Table::readField(L, entry, "maxDistance", skinned.maxDistance);
        lua::Table::readField(L, entry, "backStopDistance", skinned.backStopDistance);
        lua::Table::readField(L, entry, "backStopRadius", skinned.backStopRadius);
        settings.skinned.push_back(skinned);
        lua_pop(L, 1);
    }
}

// The vertices come from a float buffer of three numbers for each vertex or a list of `Vec3` values, and the faces, edges and tetrahedra from flat lists of vertices that take three, two and four each.
SoftBodyShape3D::Settings SoftBody3DBinding::readMesh(lua_State* L, std::span<const std::string_view> extra) {
    luaL_checktype(L, 1, LUA_TTABLE);
    lua::Table::checkFields(L, 1, {kMeshFields, kTemplateFields, Physics3DBinding::kBackendFields, extra});
    SoftBodyShape3D::Settings settings;
    lua_getfield(L, 1, "vertices");
    const std::vector<float> positions = lua::spatial3d::MeshBvhBinding::readPositions(L, -1);
    lua_pop(L, 1);
    if (positions.size() % 3 != 0) {
        throw std::invalid_argument("The vertices of a 3D soft body take three numbers for each vertex.");
    }

    for (std::size_t base = 0; base < positions.size(); base += 3) {
        settings.vertices.push_back({positions[base], positions[base + 1], positions[base + 2]});
    }

    std::vector<std::uint32_t> list;
    if (lua_getfield(L, 1, "faces") != LUA_TNIL) {
        readVertices(L, lua_gettop(L), "faces", list);
        if (list.size() % 3 != 0) {
            throw std::invalid_argument("The faces of a 3D soft body take three vertices each.");
        }

        for (std::size_t base = 0; base < list.size(); base += 3) {
            settings.faces.push_back({list[base], list[base + 1], list[base + 2]});
        }
    }

    lua_pop(L, 1);
    for (const bool bend : {false, true}) {
        if (lua_getfield(L, 1, bend ? "bendEdges" : "edges") != LUA_TNIL) {
            readVertices(L, lua_gettop(L), bend ? "bend edges" : "edges", list);
            if (list.size() % 2 != 0) {
                throw std::invalid_argument("The edges of a 3D soft body take two vertices each.");
            }

            for (std::size_t base = 0; base < list.size(); base += 2) {
                settings.edges.push_back({.first = list[base], .second = list[base + 1], .bend = bend});
            }
        }

        lua_pop(L, 1);
    }

    if (lua_getfield(L, 1, "tetrahedra") != LUA_TNIL) {
        readVertices(L, lua_gettop(L), "tetrahedra", list);
        if (list.size() % 4 != 0) {
            throw std::invalid_argument("The tetrahedra of a 3D soft body take four vertices each.");
        }

        for (std::size_t base = 0; base < list.size(); base += 4) {
            settings.tetrahedra.push_back({list[base], list[base + 1], list[base + 2], list[base + 3]});
        }
    }

    lua_pop(L, 1);
    if (lua_getfield(L, 1, "pinned") != LUA_TNIL) {
        readVertices(L, lua_gettop(L), "pinned vertices", settings.pinned);
    }

    lua_pop(L, 1);
    if (lua_getfield(L, 1, "inverseBinds") != LUA_TNIL) {
        std::vector<float> numbers;
        lua::core::FloatBufferBinding::readNumbers(L, lua_gettop(L), "inverse binds", numbers);
        if (numbers.size() % 16 != 0) {
            throw std::invalid_argument("The inverse binds of a 3D soft body take sixteen numbers for each joint, column by column.");
        }

        for (std::size_t base = 0; base < numbers.size(); base += 16) {
            haylen::math::Mat4 bind;
            std::copy_n(numbers.begin() + static_cast<std::ptrdiff_t>(base), 16, bind.values.begin());
            settings.inverseBinds.push_back(bind);
        }
    }

    lua_pop(L, 1);
    if (lua_getfield(L, 1, "skinned") != LUA_TNIL) {
        readSkinned(L, lua_gettop(L), settings);
    }

    lua_pop(L, 1);
    readTemplate(L, 1, settings);
    return settings;
}

int SoftBody3DBinding::make(lua_State* L, const SoftBodyShape3D::Settings& settings, int options) {
    const haylen::physics3d::Backend& backend = Physics3DBinding::readBackend(L, options);
    pushShape(L, backend.createSoftBodyShape(settings));
    return 1;
}

// Makes a cloth with `newCloth([{width, height, columns, rows, pin, backend, ...}])`.
int SoftBody3DBinding::newCloth(lua_State* L) {
    SoftBodyShape3D::Cloth cloth;
    if (lua_isnoneornil(L, 1)) {
        return make(L, SoftBodyShape3D::Settings::cloth(cloth), 1);
    }

    luaL_checktype(L, 1, LUA_TTABLE);
    lua::Table::checkFields(L, 1, {kClothFields, kTemplateFields, Physics3DBinding::kBackendFields});
    lua::Table::readField(L, 1, "width", cloth.width);
    lua::Table::readField(L, 1, "height", cloth.height);
    lua::Table::readField(L, 1, "columns", cloth.columns);
    lua::Table::readField(L, 1, "rows", cloth.rows);
    lua::Table::readField(L, 1, "pin", cloth.pin);
    SoftBodyShape3D::Settings settings = SoftBodyShape3D::Settings::cloth(cloth);
    readTemplate(L, 1, settings);
    return make(L, settings, 1);
}

// Makes a rope with `newRope([{start, end, segments, pinStart, pinEnd, backend, ...}])`.
int SoftBody3DBinding::newRope(lua_State* L) {
    SoftBodyShape3D::Rope rope;
    if (lua_isnoneornil(L, 1)) {
        return make(L, SoftBodyShape3D::Settings::rope(rope), 1);
    }

    luaL_checktype(L, 1, LUA_TTABLE);
    lua::Table::checkFields(L, 1, {kRopeFields, kTemplateFields, Physics3DBinding::kBackendFields});
    lua::Table::readField(L, 1, "start", rope.start);
    lua::Table::readField(L, 1, "end", rope.end);
    lua::Table::readField(L, 1, "segments", rope.segments);
    lua::Table::readField(L, 1, "pinStart", rope.pinStart);
    lua::Table::readField(L, 1, "pinEnd", rope.pinEnd);
    SoftBodyShape3D::Settings settings = SoftBodyShape3D::Settings::rope(rope);
    readTemplate(L, 1, settings);
    return make(L, settings, 1);
}

// Makes a soft box with `newSoftBox([{size, resolution, backend, ...}])`.
int SoftBody3DBinding::newSoftBox(lua_State* L) {
    SoftBodyShape3D::Box box;
    if (lua_isnoneornil(L, 1)) {
        return make(L, SoftBodyShape3D::Settings::box(box), 1);
    }

    luaL_checktype(L, 1, LUA_TTABLE);
    lua::Table::checkFields(L, 1, {kBoxFields, kTemplateFields, Physics3DBinding::kBackendFields});
    lua::Table::readField(L, 1, "size", box.size);
    lua::Table::readField(L, 1, "resolution", box.resolution);
    SoftBodyShape3D::Settings settings = SoftBodyShape3D::Settings::box(box);
    readTemplate(L, 1, settings);
    return make(L, settings, 1);
}

// Makes a balloon with `newSoftSphere([{radius, rings, segments, backend, ...}])`.
int SoftBody3DBinding::newSoftSphere(lua_State* L) {
    SoftBodyShape3D::Sphere sphere;
    if (lua_isnoneornil(L, 1)) {
        return make(L, SoftBodyShape3D::Settings::sphere(sphere), 1);
    }

    luaL_checktype(L, 1, LUA_TTABLE);
    lua::Table::checkFields(L, 1, {kSphereFields, kTemplateFields, Physics3DBinding::kBackendFields});
    lua::Table::readField(L, 1, "radius", sphere.radius);
    lua::Table::readField(L, 1, "rings", sphere.rings);
    lua::Table::readField(L, 1, "segments", sphere.segments);
    SoftBodyShape3D::Settings settings = SoftBodyShape3D::Settings::sphere(sphere);
    readTemplate(L, 1, settings);
    return make(L, settings, 1);
}

// Makes a template of the mesh with `newSoftBodyShape({vertices, faces, edges, bendEdges, tetrahedra, pinned, inverseBinds, skinned, backend, ...})`.
int SoftBody3DBinding::newSoftBodyShape(lua_State* L) {
    const SoftBodyShape3D::Settings settings = readMesh(L, {});
    return make(L, settings, 1);
}

// A template that fails to build rejects the promise with the sentence that says why.
int SoftBody3DBinding::newSoftBodyShapeAsync(lua_State* L) {
    SoftBodyShape3D::Settings settings = readMesh(L, lua::Promise::kTieOptions);
    const haylen::physics3d::Backend& backend = Physics3DBinding::readBackend(L, 1);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    // clang-format off
    engine.getService<haylen::physics3d::Physics3DPlugin>().createSoftBodyShapeAsync(std::move(settings), backend, [promise](haylen::core::JobSystem::Result<std::shared_ptr<const SoftBodyShape3D>> result) {
        promise.settle(std::move(result), [](lua_State* state, const std::shared_ptr<const SoftBodyShape3D>& shape) { pushShape(state, shape); });
    });
    // clang-format on
    promise.tie(L, 1, "physics3d.newSoftBodyShapeAsync");
    promise.push(L);
    return 1;
}

int SoftBody3DBinding::getVertexCount(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(checkShape(L, 1)->getVertexCount()));
    return 1;
}

int SoftBody3DBinding::getJointCount(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(checkShape(L, 1)->getJointCount()));
    return 1;
}

int SoftBody3DBinding::getShapeBackend(lua_State* L) {
    lua::Stack::push(L, checkShape(L, 1)->getBackendName());
    return 1;
}

// Returns the faces as a flat list of three vertices for each face with `shape:faces()`, which a mesh that draws the soft body takes as its indices.
int SoftBody3DBinding::getFaces(lua_State* L) {
    const std::shared_ptr<const SoftBodyShape3D>& shape = checkShape(L, 1);
    lua_createtable(L, static_cast<int>(shape->getFaces().size() * 3), 0);
    lua_Integer item = 1;
    for (const std::array<std::uint32_t, 3>& face : shape->getFaces()) {
        for (const std::uint32_t vertex : face) {
            lua_pushinteger(L, static_cast<lua_Integer>(vertex) + 1);
            lua_rawseti(L, -2, item);
            ++item;
        }
    }

    return 1;
}

int SoftBody3DBinding::getPinned(lua_State* L) {
    const std::shared_ptr<const SoftBodyShape3D>& shape = checkShape(L, 1);
    lua_createtable(L, static_cast<int>(shape->getPinned().size()), 0);
    lua_Integer item = 1;
    for (const std::uint32_t vertex : shape->getPinned()) {
        lua_pushinteger(L, static_cast<lua_Integer>(vertex) + 1);
        lua_rawseti(L, -2, item);
        ++item;
    }

    return 1;
}

SoftBody3D::Options SoftBody3DBinding::readOptions(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    lua::Table::checkFields(L, index, {kOptionFields});
    SoftBody3D::Options options;
    if (lua_getfield(L, index, "shape") != LUA_TNIL) {
        options.shape = checkShape(L, -1);
    }

    lua_pop(L, 1);
    lua::Table::readField(L, index, "position", options.position);
    lua::Table::readField(L, index, "rotation", options.rotation);
    lua::Table::readField(L, index, "iterations", options.iterations);
    lua::Table::readField(L, index, "pressure", options.pressure);
    lua::Table::readField(L, index, "linearDamping", options.linearDamping);
    lua::Table::readField(L, index, "maxLinearSpeed", options.maxLinearSpeed);
    lua::Table::readField(L, index, "gravityScale", options.gravityScale);
    lua::Table::readField(L, index, "friction", options.friction);
    lua::Table::readField(L, index, "restitution", options.restitution);
    lua::Table::readField(L, index, "vertexRadius", options.vertexRadius);
    lua::Table::readField(L, index, "sleepEnabled", options.sleepEnabled);
    lua::Table::readField(L, index, "doubleSided", options.doubleSided);
    if (lua_getfield(L, index, "category") != LUA_TNIL) {
        options.filter.category = BodyBinding::readCategories(L, -1, "a 3D soft body", "category");
    }

    lua_pop(L, 1);
    if (lua_getfield(L, index, "mask") != LUA_TNIL) {
        options.filter.mask = BodyBinding::readCategories(L, -1, "a 3D soft body", "mask");
    }

    lua_pop(L, 1);
    lua::Table::readField(L, index, "group", options.filter.group);
    return options;
}

// A soft body keeps its world alive, and its user value is the Lua world object.
void SoftBody3DBinding::pushSoftBody(lua_State* L, int worldIndex, const SoftBody3D& softBody) {
    const int world = lua_absindex(L, worldIndex);
    lua::Userdata::emplace<ScriptedSoftBody3D>(L, ScriptedSoftBody3D{.world = lua::Userdata::checkShared<haylen::physics3d::World>(L, world), .softBody = softBody});
    lua_pushvalue(L, world);
    lua_setiuservalue(L, -2, 1);
}

int SoftBody3DBinding::addSoftBody(lua_State* L) {
    haylen::physics3d::World& world = *lua::Userdata::checkShared<haylen::physics3d::World>(L, 1);
    const SoftBody3D softBody = world.addSoftBody(readOptions(L, 2));
    pushSoftBody(L, 1, softBody);
    return 1;
}

int SoftBody3DBinding::querySoftBodies(lua_State* L) {
    haylen::physics3d::World& world = WorldBinding::check(L);
    const auto& box = lua::Userdata::check<haylen::math::Box3D>(L, 2);
    std::uint32_t mask = ~std::uint32_t{0};
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        lua::Table::checkFields(L, 3, {kQueryFields});
        if (lua_getfield(L, 3, "mask") != LUA_TNIL) {
            mask = BodyBinding::readCategories(L, -1, "a 3D physics query", "mask");
        }

        lua_pop(L, 1);
    }

    std::vector<SoftBody3D> found;
    world.querySoftBodies(box, found, mask);
    lua_createtable(L, static_cast<int>(found.size()), 0);
    for (std::size_t place = 0; place < found.size(); ++place) {
        pushSoftBody(L, 1, found[place]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(place + 1));
    }

    return 1;
}

template <auto Getter> int SoftBody3DBinding::get(lua_State* L) {
    lua::Stack::push(L, (check(L, 1).*Getter)());
    return 1;
}

template <auto Setter, typename Value> int SoftBody3DBinding::set(lua_State* L) {
    (check(L, 1).*Setter)(lua::Stack::read<Value>(L, 3));
    return 0;
}

// Copies three floats of each vertex into a float buffer with `readPositions(buffer[, first])`, `readVelocities` or `readNormals`.
template <SoftBody3D::VertexData Which> int SoftBody3DBinding::readData(lua_State* L) {
    const SoftBody3D& softBody = check(L, 1);
    softBody.readVertices(Which, lua::core::FloatBufferBinding::readRange(L, 2));
    return 0;
}

int SoftBody3DBinding::isValid(lua_State* L) {
    lua_pushboolean(L, lua::Userdata::check<ScriptedSoftBody3D>(L, 1).softBody.isValid() ? 1 : 0);
    return 1;
}

int SoftBody3DBinding::getShape(lua_State* L) {
    pushShape(L, check(L, 1).getShape());
    return 1;
}

int SoftBody3DBinding::getSoftVertexCount(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(check(L, 1).getVertexCount()));
    return 1;
}

int SoftBody3DBinding::getCategory(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(check(L, 1).getFilter().category));
    return 1;
}

int SoftBody3DBinding::setCategory(lua_State* L) {
    SoftBody3D& softBody = check(L, 1);
    haylen::physics3d::CollisionFilter filter = softBody.getFilter();
    filter.category = BodyBinding::readCategories(L, 3, "a 3D soft body", "category");
    softBody.setFilter(filter);
    return 0;
}

int SoftBody3DBinding::getMask(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(check(L, 1).getFilter().mask));
    return 1;
}

int SoftBody3DBinding::setMask(lua_State* L) {
    SoftBody3D& softBody = check(L, 1);
    haylen::physics3d::CollisionFilter filter = softBody.getFilter();
    filter.mask = BodyBinding::readCategories(L, 3, "a 3D soft body", "mask");
    softBody.setFilter(filter);
    return 0;
}

int SoftBody3DBinding::getGroup(lua_State* L) {
    lua::Stack::push(L, check(L, 1).getFilter().group);
    return 1;
}

int SoftBody3DBinding::setGroup(lua_State* L) {
    SoftBody3D& softBody = check(L, 1);
    haylen::physics3d::CollisionFilter filter = softBody.getFilter();
    filter.group = lua::Stack::read<int>(L, 3);
    softBody.setFilter(filter);
    return 0;
}

// Gives every vertex that is not pinned the velocity of a float buffer with `writeVelocities(buffer[, first])`.
int SoftBody3DBinding::writeVelocities(lua_State* L) {
    SoftBody3D& softBody = check(L, 1);
    softBody.writeVelocities(lua::core::FloatBufferBinding::readRange(L, 2));
    return 0;
}

int SoftBody3DBinding::isPinned(lua_State* L) {
    const SoftBody3D& softBody = check(L, 1);
    lua_pushboolean(L, softBody.isPinned(readVertex(L, 2)) ? 1 : 0);
    return 1;
}

int SoftBody3DBinding::setPinned(lua_State* L) {
    SoftBody3D& softBody = check(L, 1);
    softBody.setPinned(readVertex(L, 2), lua::Stack::read<bool>(L, 3));
    return 0;
}

// Moves pinned vertices with `moveVertices(vertices, targets, seconds)`, whose targets are a float buffer of three numbers for each vertex or a list of `Vec3` values, in the storage that each soft body reuses.
int SoftBody3DBinding::moveVertices(lua_State* L) {
    ScriptedSoftBody3D& scripted = checkScripted(L, 1);
    readVertices(L, 2, "vertices to move", scripted.vertices);
    const auto seconds = lua::Stack::read<float>(L, 4);
    if (haylen::core::FloatBuffer* buffer = lua::Userdata::test<haylen::core::FloatBuffer>(L, 3)) {
        scripted.softBody.moveVertices(scripted.vertices, buffer->getValues(), seconds);
        return 0;
    }

    luaL_checktype(L, 3, LUA_TTABLE);
    scripted.targets.clear();
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, 3));
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_rawgeti(L, 3, item);
        const auto target = lua::Stack::read<haylen::math::Vec3>(L, -1);
        lua_pop(L, 1);
        scripted.targets.insert(scripted.targets.end(), {target.x, target.y, target.z});
    }

    scripted.softBody.moveVertices(scripted.vertices, scripted.targets, seconds);
    return 0;
}

int SoftBody3DBinding::attach(lua_State* L) {
    SoftBody3D& softBody = check(L, 1);
    const std::uint32_t vertex = readVertex(L, 2);
    softBody.attach(vertex, BodyBinding::check(L, 3));
    return 0;
}

int SoftBody3DBinding::detach(lua_State* L) {
    SoftBody3D& softBody = check(L, 1);
    softBody.detach(readVertex(L, 2));
    return 0;
}

// Skins the soft body with `skin(matrices[, hard])`, whose matrices of the joints in the world are a float buffer of sixteen numbers for each joint, column by column, or a list of `Mat4` values.
int SoftBody3DBinding::skin(lua_State* L) {
    ScriptedSoftBody3D& scripted = checkScripted(L, 1);
    const bool hard = lua_toboolean(L, 3) != 0;
    scripted.matrices.clear();
    if (const haylen::core::FloatBuffer* buffer = lua::Userdata::test<haylen::core::FloatBuffer>(L, 2)) {
        const std::span<const float> values = buffer->getValues();
        if (values.size() % 16 != 0) {
            throw std::invalid_argument("The matrices of the skin of a 3D soft body take sixteen numbers for each joint, column by column.");
        }

        for (std::size_t base = 0; base < values.size(); base += 16) {
            haylen::math::Mat4 matrix;
            std::copy_n(values.begin() + static_cast<std::ptrdiff_t>(base), 16, matrix.values.begin());
            scripted.matrices.push_back(matrix);
        }
    } else {
        luaL_checktype(L, 2, LUA_TTABLE);
        const auto count = static_cast<lua_Integer>(lua_rawlen(L, 2));
        for (lua_Integer item = 1; item <= count; ++item) {
            lua_rawgeti(L, 2, item);
            scripted.matrices.push_back(lua::Stack::read<haylen::math::Mat4>(L, -1));
            lua_pop(L, 1);
        }
    }

    scripted.softBody.skin(scripted.matrices, hard);
    return 0;
}

// Drags the faces toward the air with `applyWind(air, drag, seconds[, {acceleration}])`.
int SoftBody3DBinding::applyWind(lua_State* L) {
    SoftBody3D& softBody = check(L, 1);
    bool acceleration = true;
    if (!lua_isnoneornil(L, 5)) {
        luaL_checktype(L, 5, LUA_TTABLE);
        lua::Table::checkFields(L, 5, {kWindFields});
        lua::Table::readField(L, 5, "acceleration", acceleration);
    }

    softBody.applyWind(lua::Stack::read<haylen::math::Vec3>(L, 2), lua::Stack::read<float>(L, 3), acceleration, lua::Stack::read<float>(L, 4));
    return 0;
}

int SoftBody3DBinding::destroy(lua_State* L) {
    lua::Userdata::check<ScriptedSoftBody3D>(L, 1).softBody.destroy();
    return 0;
}

int SoftBody3DBinding::equal(lua_State* L) {
    const ScriptedSoftBody3D* first = lua::Userdata::test<ScriptedSoftBody3D>(L, 1);
    const ScriptedSoftBody3D* second = lua::Userdata::test<ScriptedSoftBody3D>(L, 2);
    lua_pushboolean(L, first != nullptr && second != nullptr && first->softBody == second->softBody ? 1 : 0);
    return 1;
}

void SoftBody3DBinding::addFunctions(lua_State* L) {
    const luaL_Reg functions[] = {
        {"newCloth", &lua::Binding::native<&newCloth>}, {"newRope", &lua::Binding::native<&newRope>}, {"newSoftBox", &lua::Binding::native<&newSoftBox>}, {"newSoftSphere", &lua::Binding::native<&newSoftSphere>}, {"newSoftBodyShape", &lua::Binding::native<&newSoftBodyShape>}, {"newSoftBodyShapeAsync", &lua::Binding::native<&newSoftBodyShapeAsync>}, {nullptr, nullptr},
    };
    luaL_setfuncs(L, functions, 0);
}

void SoftBody3DBinding::install(lua_State* L) {
    lua::ClassBuilder<const SoftBodyShape3D>(L).property("vertexCount", &lua::Binding::native<&getVertexCount>).property("jointCount", &lua::Binding::native<&getJointCount>).property("backend", &lua::Binding::native<&getShapeBackend>).function("faces", &lua::Binding::native<&getFaces>).function("pinned", &lua::Binding::native<&getPinned>).meta("__eq", &lua::Userdata::equal<const SoftBodyShape3D>).install();
    lua::ClassBuilder<ScriptedSoftBody3D>(L).function("readPositions", &lua::Binding::native<&readData<SoftBody3D::VertexData::Position>>).function("readVelocities", &lua::Binding::native<&readData<SoftBody3D::VertexData::Velocity>>).function("readNormals", &lua::Binding::native<&readData<SoftBody3D::VertexData::Normal>>).function("writeVelocities", &lua::Binding::native<&writeVelocities>).function("isPinned", &lua::Binding::native<&isPinned>).function("setPinned", &lua::Binding::native<&setPinned>).function("moveVertices", &lua::Binding::native<&moveVertices>).function("attach", &lua::Binding::native<&attach>).function("detach", &lua::Binding::native<&detach>).function("skin", &lua::Binding::native<&skin>).function("applyWind", &lua::Binding::native<&applyWind>).function("destroy", &lua::Binding::native<&destroy>).property("valid", &isValid).property("shape", &lua::Binding::native<&getShape>).property("vertexCount", &lua::Binding::native<&getSoftVertexCount>).property("bounds", &lua::Binding::native<&get<&SoftBody3D::getBounds>>).property("awake", &lua::Binding::native<&get<&SoftBody3D::isAwake>>, &lua::Binding::native<&set<&SoftBody3D::setAwake, bool>>).property("iterations", &lua::Binding::native<&get<&SoftBody3D::getIterations>>, &lua::Binding::native<&set<&SoftBody3D::setIterations, int>>).property("pressure", &lua::Binding::native<&get<&SoftBody3D::getPressure>>, &lua::Binding::native<&set<&SoftBody3D::setPressure, float>>).property("linearDamping", &lua::Binding::native<&get<&SoftBody3D::getLinearDamping>>, &lua::Binding::native<&set<&SoftBody3D::setLinearDamping, float>>).property("maxLinearSpeed", &lua::Binding::native<&get<&SoftBody3D::getMaxLinearSpeed>>, &lua::Binding::native<&set<&SoftBody3D::setMaxLinearSpeed, float>>).property("gravityScale", &lua::Binding::native<&get<&SoftBody3D::getGravityScale>>, &lua::Binding::native<&set<&SoftBody3D::setGravityScale, float>>).property("friction", &lua::Binding::native<&get<&SoftBody3D::getFriction>>, &lua::Binding::native<&set<&SoftBody3D::setFriction, float>>).property("restitution", &lua::Binding::native<&get<&SoftBody3D::getRestitution>>, &lua::Binding::native<&set<&SoftBody3D::setRestitution, float>>).property("vertexRadius", &lua::Binding::native<&get<&SoftBody3D::getVertexRadius>>, &lua::Binding::native<&set<&SoftBody3D::setVertexRadius, float>>).property("volume", &lua::Binding::native<&get<&SoftBody3D::getVolume>>).property("category", &lua::Binding::native<&getCategory>, &lua::Binding::native<&setCategory>).property("mask", &lua::Binding::native<&getMask>, &lua::Binding::native<&setMask>).property("group", &lua::Binding::native<&getGroup>, &lua::Binding::native<&setGroup>).meta("__eq", &equal).install();
}

} // namespace haylen::lua::physics3d
