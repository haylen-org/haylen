#include "3d/physics/PhysicsWorldQuery3DBinding.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string_view>

#include "3d/physics/Body3DBinding.hpp"
#include "3d/physics/CollisionShape3DBinding.hpp"
#include "3d/physics/Physics3DBinding.hpp"
#include "3d/physics/PhysicsWorld3DBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/lua/3d/RayWorlds3D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Cancellation.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Sphere3D.hpp"

namespace haylen::lua::physics3d {

using haylen::physics3d::Body3D;
using haylen::physics3d::PhysicsWorld3D;
using haylen::physics3d::RayBatch3D;
using haylen::physics3d::RaycastHit3D;
using haylen::physics3d::ShapeHit3D;

// The bodies to ignore are one body or a list of bodies.
void PhysicsWorldQuery3DBinding::readFilterFields(lua_State* L, int index, const lua::Options& fields, Filter& filter) {
    if (lua_getfield(L, index, "mask") != LUA_TNIL) {
        filter.mask = Body3DBinding::readCategories(L, -1, "a 3D physics query", "mask");
    }

    lua_pop(L, 1);
    fields.read("sensors", filter.sensors);
    lua_getfield(L, index, "ignore");
    filter.ignore = readIgnored(L);
    lua_pop(L, 1);
}

PhysicsWorldQuery3DBinding::Segments::Segments(lua_State* L, PhysicsWorld3D& value, int options) : world(value) {
    if (world.isDestroyed()) {
        throw std::runtime_error("The 3D physics world was destroyed.");
    }

    if (options != 0) {
        readFilterFields(L, options, lua::Options::unchecked(L, options), filter);
    }
}

std::optional<haylen::math::RayHit3D> PhysicsWorldQuery3DBinding::Segments::operator()(const haylen::math::Ray3D& segment) const {
    const std::optional<RaycastHit3D> met = world.raycast(segment, filter.get());
    if (!met) {
        return std::nullopt;
    }

    return met->hit;
}

std::vector<Body3D> PhysicsWorldQuery3DBinding::readIgnored(lua_State* L) {
    std::vector<Body3D> bodies;
    if (lua_isnil(L, -1)) {
        return bodies;
    }

    if (lua_isuserdata(L, -1)) {
        bodies.push_back(lua::Userdata::check<ScriptedBody3D>(L, -1).body);
        return bodies;
    }

    lua::Table::requireType(L, "ignore", LUA_TTABLE);
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, -1));
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_rawgeti(L, -1, item);
        lua::Table::requireItemType(L, "ignore", item, LUA_TUSERDATA);
        bodies.push_back(lua::Userdata::check<ScriptedBody3D>(L, -1).body);
        lua_pop(L, 1);
    }

    return bodies;
}

void PhysicsWorldQuery3DBinding::pushIgnored(lua_State* L, int worldIndex, const std::vector<Body3D>& bodies) {
    const int world = lua_absindex(L, worldIndex);
    lua_createtable(L, static_cast<int>(bodies.size()), 0);
    for (std::size_t index = 0; index < bodies.size(); ++index) {
        Physics3DBinding::pushBody(L, world, bodies[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

PhysicsWorldQuery3DBinding::Filter PhysicsWorldQuery3DBinding::readFilter(lua_State* L, int index, std::span<const std::string_view> extra) {
    Filter filter;
    if (lua_isnoneornil(L, index)) {
        return filter;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kFilterFields, extra});
    readFilterFields(L, index, fields, filter);
    return filter;
}

PhysicsWorldQuery3DBinding::ShapeOptions PhysicsWorldQuery3DBinding::readShapeOptions(lua_State* L, int index, std::span<const std::string_view> extra) {
    ShapeOptions options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kShapeFields, kFilterFields, extra});
    fields.read("rotation", options.rotation);
    readFilterFields(L, index, fields, options.filter);
    return options;
}

void PhysicsWorldQuery3DBinding::pushHit(lua_State* L, int worldIndex, const std::optional<RaycastHit3D>& hit) {
    if (!hit) {
        lua_pushnil(L);
        return;
    }

    const int world = lua_absindex(L, worldIndex);
    lua_createtable(L, 0, 6);
    lua::Stack::push(L, hit->hit.point);
    lua_setfield(L, -2, "point");
    lua::Stack::push(L, hit->hit.normal);
    lua_setfield(L, -2, "normal");
    lua::Stack::push(L, hit->hit.distance);
    lua_setfield(L, -2, "distance");
    lua::Stack::push(L, hit->hit.fraction);
    lua_setfield(L, -2, "fraction");
    Physics3DBinding::pushBody(L, world, hit->body);
    lua_setfield(L, -2, "body");
    if (hit->shape) {
        lua_pushinteger(L, static_cast<lua_Integer>(*hit->shape) + 1);
        lua_setfield(L, -2, "shape");
    }
}

int PhysicsWorldQuery3DBinding::beginResults(lua_State* L, int options, std::size_t count) {
    if (!lua_isnoneornil(L, options)) {
        if (lua_getfield(L, options, "results") != LUA_TNIL) {
            lua::Table::requireType(L, "results", LUA_TTABLE);
            return lua_gettop(L);
        }

        lua_pop(L, 1);
    }

    lua_createtable(L, static_cast<int>(count), 0);
    return lua_gettop(L);
}

void PhysicsWorldQuery3DBinding::endResults(lua_State* L, int table, std::size_t count) {
    const auto length = static_cast<std::size_t>(lua_rawlen(L, table));
    for (std::size_t index = length; index > count; --index) {
        lua_pushnil(L);
        lua_rawseti(L, table, static_cast<lua_Integer>(index));
    }
}

void PhysicsWorldQuery3DBinding::pushHits(lua_State* L, const std::vector<RaycastHit3D>& hits, int options) {
    const int table = beginResults(L, options, hits.size());
    for (std::size_t index = 0; index < hits.size(); ++index) {
        pushHit(L, 1, hits[index]);
        lua_rawseti(L, table, static_cast<lua_Integer>(index + 1));
    }

    endResults(L, table, hits.size());
}

void PhysicsWorldQuery3DBinding::pushBodies(lua_State* L, const std::vector<Body3D>& bodies, int options) {
    const int table = beginResults(L, options, bodies.size());
    for (std::size_t index = 0; index < bodies.size(); ++index) {
        Physics3DBinding::pushBody(L, 1, bodies[index]);
        lua_rawseti(L, table, static_cast<lua_Integer>(index + 1));
    }

    endResults(L, table, bodies.size());
}

int PhysicsWorldQuery3DBinding::castRay(lua_State* L, bool any) {
    PhysicsWorld3D& world = PhysicsWorld3DBinding::check(L);
    const auto& ray = lua::Userdata::check<haylen::math::Ray3D>(L, 2);
    const Filter filter = readFilter(L, 3);
    pushHit(L, 1, any ? world.raycastAny(ray, filter.get()) : world.raycast(ray, filter.get()));
    return 1;
}

// Returns the closest hit of a `Ray3D` with `raycast(ray[, filter])`, or `nil`.
int PhysicsWorldQuery3DBinding::raycast(lua_State* L) {
    return castRay(L, false);
}

// Returns the first hit that the ray finds with `raycastAny(ray[, filter])`, or `nil`.
int PhysicsWorldQuery3DBinding::raycastAny(lua_State* L) {
    return castRay(L, true);
}

// Returns every surface that the ray enters with `raycastAll(ray[, filter])`, from its start.
int PhysicsWorldQuery3DBinding::raycastAll(lua_State* L) {
    PhysicsWorld3D& world = PhysicsWorld3DBinding::check(L);
    const auto& ray = lua::Userdata::check<haylen::math::Ray3D>(L, 2);
    const Filter filter = readFilter(L, 3, kResultsFields);
    std::vector<RaycastHit3D> hits;
    world.raycastAll(ray, hits, filter.get());
    pushHits(L, hits, 3);
    return 1;
}

int PhysicsWorldQuery3DBinding::castShapeOnce(lua_State* L, bool any) {
    PhysicsWorld3D& world = PhysicsWorld3DBinding::check(L);
    const std::shared_ptr<const haylen::physics3d::CollisionShape3D> shape = CollisionShape3DBinding::check(L, 2);
    const auto position = lua::Stack::read<haylen::math::Vec3>(L, 3);
    const auto motion = lua::Stack::read<haylen::math::Vec3>(L, 4);
    const ShapeOptions options = readShapeOptions(L, 5);
    const Body3D::Transform placed{.position = position, .rotation = options.rotation};
    pushHit(L, 1, any ? world.castShapeAny(*shape, placed, motion, options.filter.get()) : world.castShape(*shape, placed, motion, options.filter.get()));
    return 1;
}

// Returns the closest hit of a shape that moves from a position by a motion with `castShape(shape, position, motion[, options])`, or `nil`.
int PhysicsWorldQuery3DBinding::castShape(lua_State* L) {
    return castShapeOnce(L, false);
}

int PhysicsWorldQuery3DBinding::castShapeAny(lua_State* L) {
    return castShapeOnce(L, true);
}

int PhysicsWorldQuery3DBinding::castShapeAll(lua_State* L) {
    PhysicsWorld3D& world = PhysicsWorld3DBinding::check(L);
    const std::shared_ptr<const haylen::physics3d::CollisionShape3D> shape = CollisionShape3DBinding::check(L, 2);
    const auto position = lua::Stack::read<haylen::math::Vec3>(L, 3);
    const auto motion = lua::Stack::read<haylen::math::Vec3>(L, 4);
    const ShapeOptions options = readShapeOptions(L, 5, kResultsFields);
    std::vector<RaycastHit3D> hits;
    world.castShapeAll(*shape, {.position = position, .rotation = options.rotation}, motion, hits, options.filter.get());
    pushHits(L, hits, 5);
    return 1;
}

// Returns every overlap of a shape where it stands with `collideShape(shape, position[, options])`.
int PhysicsWorldQuery3DBinding::collideShape(lua_State* L) {
    PhysicsWorld3D& world = PhysicsWorld3DBinding::check(L);
    const std::shared_ptr<const haylen::physics3d::CollisionShape3D> shape = CollisionShape3DBinding::check(L, 2);
    const auto position = lua::Stack::read<haylen::math::Vec3>(L, 3);
    const ShapeOptions options = readShapeOptions(L, 4, kResultsFields);
    std::vector<ShapeHit3D> hits;
    world.collideShape(*shape, {.position = position, .rotation = options.rotation}, hits, options.filter.get());
    const int table = beginResults(L, 4, hits.size());
    for (std::size_t index = 0; index < hits.size(); ++index) {
        const ShapeHit3D& hit = hits[index];
        lua_createtable(L, 0, 5);
        Physics3DBinding::pushBody(L, 1, hit.body);
        lua_setfield(L, -2, "body");
        lua::Stack::push(L, hit.point);
        lua_setfield(L, -2, "point");
        lua::Stack::push(L, hit.normal);
        lua_setfield(L, -2, "normal");
        lua::Stack::push(L, hit.depth);
        lua_setfield(L, -2, "depth");
        if (hit.shape) {
            lua_pushinteger(L, static_cast<lua_Integer>(*hit.shape) + 1);
            lua_setfield(L, -2, "shape");
        }

        lua_rawseti(L, table, static_cast<lua_Integer>(index + 1));
    }

    endResults(L, table, hits.size());
    return 1;
}

// Returns the bodies that a shape overlaps where it stands with `overlapShape(shape, position[, options])`, each once.
int PhysicsWorldQuery3DBinding::overlapShape(lua_State* L) {
    PhysicsWorld3D& world = PhysicsWorld3DBinding::check(L);
    const std::shared_ptr<const haylen::physics3d::CollisionShape3D> shape = CollisionShape3DBinding::check(L, 2);
    const auto position = lua::Stack::read<haylen::math::Vec3>(L, 3);
    const ShapeOptions options = readShapeOptions(L, 4, kResultsFields);
    std::vector<Body3D> bodies;
    world.overlapShape(*shape, {.position = position, .rotation = options.rotation}, bodies, options.filter.get());
    pushBodies(L, bodies, 4);
    return 1;
}

// Returns the bodies whose shape holds a point with `queryPoint(point[, filter])`.
int PhysicsWorldQuery3DBinding::queryPoint(lua_State* L) {
    PhysicsWorld3D& world = PhysicsWorld3DBinding::check(L);
    const auto point = lua::Stack::read<haylen::math::Vec3>(L, 2);
    const Filter filter = readFilter(L, 3, kResultsFields);
    std::vector<Body3D> bodies;
    world.queryPoint(point, bodies, filter.get());
    pushBodies(L, bodies, 3);
    return 1;
}

// Returns the bodies whose shape overlaps a `Sphere3D` with `querySphere(sphere[, filter])`.
int PhysicsWorldQuery3DBinding::querySphere(lua_State* L) {
    PhysicsWorld3D& world = PhysicsWorld3DBinding::check(L);
    const auto& sphere = lua::Userdata::check<haylen::math::Sphere3D>(L, 2);
    const Filter filter = readFilter(L, 3, kResultsFields);
    std::vector<Body3D> bodies;
    world.querySphere(sphere, bodies, filter.get());
    pushBodies(L, bodies, 3);
    return 1;
}

// Returns the bodies whose bounds overlap a `Box3D` with `queryBox(box[, filter])`.
int PhysicsWorldQuery3DBinding::queryBox(lua_State* L) {
    PhysicsWorld3D& world = PhysicsWorld3DBinding::check(L);
    const auto& box = lua::Userdata::check<haylen::math::Box3D>(L, 2);
    const Filter filter = readFilter(L, 3, kResultsFields);
    std::vector<Body3D> bodies;
    world.queryBox(box, bodies, filter.get());
    pushBodies(L, bodies, 3);
    return 1;
}

// Casts every ray of a batch with `raycastBatch(batch[, filter])`. The batch keeps the world, which hands out the bodies of its hits.
int PhysicsWorldQuery3DBinding::raycastBatch(lua_State* L) {
    PhysicsWorld3D& world = PhysicsWorld3DBinding::check(L);
    RayBatch3D& batch = checkBatch(L, 2);
    const Filter filter = readFilter(L, 3);
    world.raycastBatch(batch, filter.get());
    lua_pushvalue(L, 1);
    lua_setiuservalue(L, 2, 1);
    return 0;
}

// Casts a batch on the workers with `raycastBatchAsync(batch[, filter])`, whose filter also takes `owner` and `cancel`, and returns a promise that resolves with the batch once every ray is cast. A world destroyed before the casts reach the frame thread rejects the promise with the code `cancelled`, since the hits name bodies of a world that is gone.
int PhysicsWorldQuery3DBinding::raycastBatchAsync(lua_State* L) {
    PhysicsWorld3D& world = PhysicsWorld3DBinding::check(L);
    const std::weak_ptr<PhysicsWorld3D> held = lua::Userdata::checkShared<PhysicsWorld3D>(L, 1);
    const std::shared_ptr<RayBatch3D>& batch = lua::Userdata::checkShared<RayBatch3D>(L, 2);
    const Filter filter = readFilter(L, 3, lua::Promise::kTieOptions);
    lua::Cancellation::check(L, 3);
    const lua::Promise promise(lua::Runtime::getEngine(L));
    const auto owner = std::make_shared<lua::Reference>(L, 2);
    const std::function<void(lua_State*)> pushBatch = [owner](lua_State* state) { owner->push(state); };
    const haylen::core::Failure destroyed{.code = "cancelled", .message = "The call \"world:raycastBatchAsync\" was cancelled because its world was destroyed."};
    // clang-format off
    world.raycastBatchAsync(batch, filter.get(), [promise, pushBatch, destroyed, held] {
        const std::shared_ptr<PhysicsWorld3D> cast = held.lock();
        if (cast == nullptr || cast->isDestroyed()) {
            promise.rejectHandled(destroyed);
            return;
        }

        promise.resolveWith(pushBatch);
    });
    // clang-format on
    lua_pushvalue(L, 1);
    lua_setiuservalue(L, 2, 1);
    promise.tie(L, 3, "world:raycastBatchAsync");
    promise.push(L);
    return 1;
}

RayBatch3D& PhysicsWorldQuery3DBinding::checkBatch(lua_State* L, int index) {
    return *lua::Userdata::checkShared<RayBatch3D>(L, index);
}

std::size_t PhysicsWorldQuery3DBinding::readBatchIndex(lua_State* L, int index) {
    const auto position = lua::Stack::read<lua_Integer>(L, index);
    luaL_argcheck(L, position >= 1 && static_cast<std::size_t>(position) <= checkBatch(L, 1).size(), index, "the ray index is outside the batch");
    return static_cast<std::size_t>(position - 1);
}

// Makes a batch of rays of length zero with `newRayBatch([count])`.
int PhysicsWorldQuery3DBinding::newRayBatch(lua_State* L) {
    const std::size_t count = lua_isnoneornil(L, 1) ? std::size_t{0} : lua::Stack::read<std::size_t>(L, 1);
    auto batch = std::make_shared<RayBatch3D>();
    batch->resize(count);
    lua::Userdata::emplace<RayBatch3D>(L, std::move(batch));
    return 1;
}

int PhysicsWorldQuery3DBinding::batchSize(lua_State* L) {
    lua::Stack::push(L, checkBatch(L, 1).size());
    return 1;
}

int PhysicsWorldQuery3DBinding::setBatchSize(lua_State* L) {
    checkBatch(L, 1).resize(lua::Stack::read<std::size_t>(L, 3));
    return 0;
}

int PhysicsWorldQuery3DBinding::isBatchCasting(lua_State* L) {
    lua::Stack::push(L, checkBatch(L, 1).isCasting());
    return 1;
}

// Sets a ray of the batch to a `Ray3D` with `setRay(index, ray)`.
int PhysicsWorldQuery3DBinding::batchSetRay(lua_State* L) {
    checkBatch(L, 1).setRay(readBatchIndex(L, 2), lua::Userdata::check<haylen::math::Ray3D>(L, 3));
    return 0;
}

int PhysicsWorldQuery3DBinding::batchRay(lua_State* L) {
    lua::Stack::push(L, checkBatch(L, 1).getRay(readBatchIndex(L, 2)));
    return 1;
}

// Returns the hit table of a ray from the last cast with `hit(index)`, or `nil`.
int PhysicsWorldQuery3DBinding::batchHit(lua_State* L) {
    const std::optional<RaycastHit3D>& hit = checkBatch(L, 1).getHit(readBatchIndex(L, 2));
    if (!hit || lua_getiuservalue(L, 1, 1) != LUA_TUSERDATA) {
        lua_pushnil(L);
        return 1;
    }

    pushHit(L, -1, hit);
    return 1;
}

// Returns the body that a ray hit in the last cast with `body(index)`, or `nil`.
int PhysicsWorldQuery3DBinding::batchBody(lua_State* L) {
    const std::optional<RaycastHit3D>& hit = checkBatch(L, 1).getHit(readBatchIndex(L, 2));
    if (!hit || lua_getiuservalue(L, 1, 1) != LUA_TUSERDATA) {
        lua_pushnil(L);
        return 1;
    }

    Physics3DBinding::pushBody(L, -1, hit->body);
    return 1;
}

// Sets every ray from seven floats each with `writeRays(buffer[, first])`, from the position `first` of the buffer.
int PhysicsWorldQuery3DBinding::batchWriteRays(lua_State* L) {
    RayBatch3D& batch = checkBatch(L, 1);
    const std::span<const float> values = lua::Userdata::check<haylen::core::FloatBuffer>(L, 2).getValues();
    const lua_Integer first = luaL_optinteger(L, 3, 1);
    luaL_argcheck(L, first >= 1 && static_cast<std::size_t>(first) <= values.size() + 1, 3, "the first position is outside the buffer");
    batch.writeRays(values.subspan(static_cast<std::size_t>(first - 1)));
    return 0;
}

// Copies the hit of every ray into eight floats each with `readHits(buffer[, first])`, from the position `first` of the buffer.
int PhysicsWorldQuery3DBinding::batchReadHits(lua_State* L) {
    const RayBatch3D& batch = checkBatch(L, 1);
    const std::span<float> values = lua::Userdata::check<haylen::core::FloatBuffer>(L, 2).getValues();
    const lua_Integer first = luaL_optinteger(L, 3, 1);
    luaL_argcheck(L, first >= 1 && static_cast<std::size_t>(first) <= values.size() + 1, 3, "the first position is outside the buffer");
    batch.readHits(values.subspan(static_cast<std::size_t>(first - 1)));
    return 0;
}

void PhysicsWorldQuery3DBinding::addFunctions(lua_State* L) {
    lua_pushcfunction(L, &lua::Binding::native<&newRayBatch>);
    lua_setfield(L, -2, "newRayBatch");
}

void PhysicsWorldQuery3DBinding::install(lua_State* L) {
    lua::RayWorlds3D::add<PhysicsWorld3D, Segments>(L);
    lua::ClassBuilder<RayBatch3D>(L).property("size", &lua::Binding::native<&batchSize>, &lua::Binding::native<&setBatchSize>).property("casting", &lua::Binding::native<&isBatchCasting>).function("setRay", &lua::Binding::native<&batchSetRay>).function("ray", &lua::Binding::native<&batchRay>).function("hit", &lua::Binding::native<&batchHit>).function("body", &lua::Binding::native<&batchBody>).function("writeRays", &lua::Binding::native<&batchWriteRays>).function("readHits", &lua::Binding::native<&batchReadHits>).install();
}

} // namespace haylen::lua::physics3d
