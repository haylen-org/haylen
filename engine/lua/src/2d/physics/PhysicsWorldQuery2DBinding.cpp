#include "2d/physics/PhysicsWorldQuery2DBinding.hpp"

#include <array>
#include <cmath>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "2d/physics/CollisionShape2DBinding.hpp"
#include "2d/physics/Physics2DBinding.hpp"
#include "2d/physics/PhysicsWorld2DBinding.hpp"
#include "2d/physics/ScriptedHandle2D.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/2d/graphics/DebugDraw2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/physics/PathPredictor2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/RayDebugDraw2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Cancellation.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Circle2D.hpp"
#include "haylen/math/Ray2D.hpp"
#include "haylen/math/Raycast2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/text/FontLibrary.hpp"

namespace haylen::lua {

template <> struct Type<haylen::physics2d::RayBatch2D> {
    static constexpr const char* kName = "haylen.RayBatch2D";
    using Storage = std::shared_ptr<haylen::physics2d::RayBatch2D>;
};

template <> struct Type<haylen::physics2d::RayDebugDraw2D> {
    static constexpr const char* kName = "haylen.RayDebugDraw2D";
    using Storage = haylen::physics2d::RayDebugDraw2D;
};

} // namespace haylen::lua

namespace haylen::lua::physics2d {

using haylen::physics2d::Body2D;
using haylen::physics2d::PhysicsWorld2D;
using haylen::physics2d::RayBatch2D;
using haylen::physics2d::RaycastHit2D;

// The bodies are one body or a list of bodies.
std::vector<Body2D> PhysicsWorldQuery2DBinding::readBodies(lua_State* L, int index) {
    std::vector<Body2D> bodies;
    const int type = lua_type(L, index);
    if (type == LUA_TUSERDATA) {
        bodies.push_back(lua::Userdata::check<ScriptedHandle2D<Body2D>>(L, index).handle);
        return bodies;
    }

    if (type != LUA_TTABLE) {
        lua::Table::requireType(L, "ignore", LUA_TTABLE);
    }

    const int list = lua_absindex(L, index);
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, list));
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_rawgeti(L, list, item);
        lua::Table::requireItemType(L, "ignore", item, LUA_TUSERDATA);
        bodies.push_back(lua::Userdata::check<ScriptedHandle2D<Body2D>>(L, -1).handle);
        lua_pop(L, 1);
    }

    return bodies;
}

void PhysicsWorldQuery2DBinding::readFilterFields(lua_State* L, int index, const lua::Options& fields, Filter& filter, bool casts) {
    if (lua_getfield(L, index, "mask") != LUA_TNIL) {
        filter.mask = CollisionShape2DBinding::readCategories(L, -1, "a 2D physics query", "mask");
    }

    lua_pop(L, 1);
    fields.read("sensors", filter.sensors);
    if (lua_getfield(L, index, "ignore") != LUA_TNIL) {
        filter.ignore = readBodies(L, -1);
    }

    lua_pop(L, 1);
    if (!casts) {
        return;
    }

    if (lua_getfield(L, index, "accept") == LUA_TNIL) {
        lua_pop(L, 1);
        return;
    }

    // The function stays on the stack while the cast runs.
    lua::Table::requireType(L, "accept", LUA_TFUNCTION);
    const int function = lua_gettop(L);
    // clang-format off
    filter.accept = [L, function](const RaycastHit2D& hit) {
        lua_pushvalue(L, function);
        pushHit(L, 1, hit);
        lua_call(L, 1, 1);
        const bool accepted = lua_toboolean(L, -1) != 0;
        lua_pop(L, 1);
        return accepted;
    };
    // clang-format on
}

PhysicsWorldQuery2DBinding::Filter PhysicsWorldQuery2DBinding::readFilter(lua_State* L, int index, bool casts, std::span<const std::string_view> extra) {
    Filter filter;
    if (lua_isnoneornil(L, index)) {
        return filter;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const std::span<const std::string_view> accept = casts ? std::span<const std::string_view>(kAcceptFields) : std::span<const std::string_view>();
    const lua::Options fields(L, index, {kFilterFields, accept, extra});
    readFilterFields(L, index, fields, filter, casts);
    return filter;
}

PhysicsWorldQuery2DBinding::ShapeOptions PhysicsWorldQuery2DBinding::readShapeOptions(lua_State* L, int index, std::span<const std::string_view> extra) {
    ShapeOptions options;
    if (lua_isnoneornil(L, index)) {
        return options;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kShapeFields, kFilterFields, kAcceptFields, extra});
    fields.read("rotation", options.rotation);
    readFilterFields(L, index, fields, options.filter, true);
    return options;
}

void PhysicsWorldQuery2DBinding::pushHit(lua_State* L, int worldIndex, const RaycastHit2D& hit) {
    const int world = lua_absindex(L, worldIndex);
    lua_createtable(L, 0, 6);
    lua::Stack::push(L, hit.hit.point);
    lua_setfield(L, -2, "point");
    lua::Stack::push(L, hit.hit.normal);
    lua_setfield(L, -2, "normal");
    lua::Stack::push(L, hit.hit.distance);
    lua_setfield(L, -2, "distance");
    lua::Stack::push(L, hit.hit.fraction);
    lua_setfield(L, -2, "fraction");
    Physics2DBinding::push(L, world, hit.body);
    lua_setfield(L, -2, "body");
    Physics2DBinding::pushChild(L, hit.shape);
    lua_setfield(L, -2, "shape");
}

void PhysicsWorldQuery2DBinding::pushResult(lua_State* L, const std::optional<RaycastHit2D>& hit) {
    if (!hit) {
        lua_pushnil(L);
        return;
    }

    pushHit(L, 1, *hit);
}

int PhysicsWorldQuery2DBinding::beginResults(lua_State* L, int options, std::size_t count) {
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

void PhysicsWorldQuery2DBinding::endResults(lua_State* L, int table, std::size_t count) {
    const auto length = static_cast<std::size_t>(lua_rawlen(L, table));
    for (std::size_t index = length; index > count; --index) {
        lua_pushnil(L);
        lua_rawseti(L, table, static_cast<lua_Integer>(index));
    }
}

void PhysicsWorldQuery2DBinding::pushHits(lua_State* L, std::span<const RaycastHit2D> hits, int options) {
    const int table = beginResults(L, options, hits.size());
    for (std::size_t index = 0; index < hits.size(); ++index) {
        pushHit(L, 1, hits[index]);
        lua_rawseti(L, table, static_cast<lua_Integer>(index + 1));
    }

    endResults(L, table, hits.size());
}

void PhysicsWorldQuery2DBinding::pushBodies(lua_State* L, std::span<const Body2D> bodies, int options) {
    const int table = beginResults(L, options, bodies.size());
    for (std::size_t index = 0; index < bodies.size(); ++index) {
        Physics2DBinding::push(L, 1, bodies[index]);
        lua_rawseti(L, table, static_cast<lua_Integer>(index + 1));
    }

    endResults(L, table, bodies.size());
}

void PhysicsWorldQuery2DBinding::record(lua_State* L, haylen::math::Vec2 from, haylen::math::Vec2 to, const std::optional<RaycastHit2D>& hit) {
    lua_getiuservalue(L, 1, 1);
    if (lua_getfield(L, -1, "rayDebug") == LUA_TUSERDATA) {
        const std::optional<haylen::physics2d::RayDebugDraw2D::Hit> mark = hit ? std::optional<haylen::physics2d::RayDebugDraw2D::Hit>{{.point = hit->hit.point, .normal = hit->hit.normal}} : std::nullopt;
        lua::Userdata::check<haylen::physics2d::RayDebugDraw2D>(L, -1).add(lua::Runtime::getEngine(L).getClock().getFrameIndex(), from, to, mark);
    }

    lua_pop(L, 2);
}

int PhysicsWorldQuery2DBinding::castRay(lua_State* L, bool any) {
    PhysicsWorld2D& world = PhysicsWorld2DBinding::check(L);
    lua_settop(L, 3);
    const auto& ray = lua::Userdata::check<haylen::math::Ray2D>(L, 2);
    const Filter filter = readFilter(L, 3, true);
    const std::optional<RaycastHit2D> hit = any ? world.raycastAny(ray, filter.get()) : world.raycast(ray, filter.get());
    record(L, ray.origin, std::isfinite(ray.length) ? ray.getEndPoint() : ray.origin, hit);
    pushResult(L, hit);
    return 1;
}

// Returns the closest hit of a `Ray2D` with `raycast(ray[, filter])`, or `nil`.
int PhysicsWorldQuery2DBinding::raycast(lua_State* L) {
    return castRay(L, false);
}

// Returns the first hit that the ray finds with `raycastAny(ray[, filter])`, or `nil`.
int PhysicsWorldQuery2DBinding::raycastAny(lua_State* L) {
    return castRay(L, true);
}

// Returns every hit of the ray with `raycastAll(ray[, filter])`, from its start.
int PhysicsWorldQuery2DBinding::raycastAll(lua_State* L) {
    PhysicsWorld2D& world = PhysicsWorld2DBinding::check(L);
    lua_settop(L, 3);
    const auto& ray = lua::Userdata::check<haylen::math::Ray2D>(L, 2);
    const Filter filter = readFilter(L, 3, true, kResultsFields);
    std::vector<RaycastHit2D> hits;
    world.raycastAll(ray, hits, filter.get());
    record(L, ray.origin, std::isfinite(ray.length) ? ray.getEndPoint() : ray.origin, hits.empty() ? std::nullopt : std::optional<RaycastHit2D>{hits.back()});
    pushHits(L, hits, 3);
    return 1;
}

int PhysicsWorldQuery2DBinding::castShapeOnce(lua_State* L, bool any) {
    PhysicsWorld2D& world = PhysicsWorld2DBinding::check(L);
    lua_settop(L, 5);
    const std::shared_ptr<const haylen::physics2d::CollisionShape2D>& shape = CollisionShape2DBinding::check(L, 2);
    const auto position = lua::Stack::read<haylen::math::Vec2>(L, 3);
    const auto motion = lua::Stack::read<haylen::math::Vec2>(L, 4);
    const ShapeOptions options = readShapeOptions(L, 5);
    const Body2D::Transform start{.position = position, .rotation = options.rotation};
    const std::optional<RaycastHit2D> hit = any ? world.castShapeAny(*shape, start, motion, options.filter.get()) : world.castShape(*shape, start, motion, options.filter.get());
    record(L, position, position + motion, hit);
    pushResult(L, hit);
    return 1;
}

// Returns the closest hit of a shape that moves from a position by a motion with `castShape(shape, position, motion[, options])`, or `nil`.
int PhysicsWorldQuery2DBinding::castShape(lua_State* L) {
    return castShapeOnce(L, false);
}

int PhysicsWorldQuery2DBinding::castShapeAny(lua_State* L) {
    return castShapeOnce(L, true);
}

// Returns every hit of the moving shape with `castShapeAll(shape, position, motion[, options])`, from its start.
int PhysicsWorldQuery2DBinding::castShapeAll(lua_State* L) {
    PhysicsWorld2D& world = PhysicsWorld2DBinding::check(L);
    lua_settop(L, 5);
    const std::shared_ptr<const haylen::physics2d::CollisionShape2D>& shape = CollisionShape2DBinding::check(L, 2);
    const auto position = lua::Stack::read<haylen::math::Vec2>(L, 3);
    const auto motion = lua::Stack::read<haylen::math::Vec2>(L, 4);
    const ShapeOptions options = readShapeOptions(L, 5, kResultsFields);
    std::vector<RaycastHit2D> hits;
    world.castShapeAll(*shape, {.position = position, .rotation = options.rotation}, motion, hits, options.filter.get());
    record(L, position, position + motion, hits.empty() ? std::nullopt : std::optional<RaycastHit2D>{hits.back()});
    pushHits(L, hits, 5);
    return 1;
}

// Returns the bodies that a shape overlaps where it stands with `overlapShape(shape, position[, options])`.
int PhysicsWorldQuery2DBinding::overlapShape(lua_State* L) {
    PhysicsWorld2D& world = PhysicsWorld2DBinding::check(L);
    const std::shared_ptr<const haylen::physics2d::CollisionShape2D>& shape = CollisionShape2DBinding::check(L, 2);
    const auto position = lua::Stack::read<haylen::math::Vec2>(L, 3);
    ShapeOptions options;
    if (!lua_isnoneornil(L, 4)) {
        luaL_checktype(L, 4, LUA_TTABLE);
        const lua::Options fields(L, 4, {kShapeFields, kFilterFields, kResultsFields});
        fields.read("rotation", options.rotation);
        readFilterFields(L, 4, fields, options.filter, false);
    }

    std::vector<Body2D> bodies;
    world.overlapShape(*shape, {.position = position, .rotation = options.rotation}, bodies, options.filter.get());
    pushBodies(L, bodies, 4);
    return 1;
}

int PhysicsWorldQuery2DBinding::queryPoint(lua_State* L) {
    PhysicsWorld2D& world = PhysicsWorld2DBinding::check(L);
    const auto point = lua::Stack::read<haylen::math::Vec2>(L, 2);
    std::vector<Body2D> bodies;
    world.queryPoint(point, bodies, readFilter(L, 3, false, kResultsFields).get());
    pushBodies(L, bodies, 3);
    return 1;
}

int PhysicsWorldQuery2DBinding::queryCircle(lua_State* L) {
    PhysicsWorld2D& world = PhysicsWorld2DBinding::check(L);
    const auto circle = lua::Stack::read<haylen::math::Circle2D>(L, 2);
    std::vector<Body2D> bodies;
    world.queryCircle(circle, bodies, readFilter(L, 3, false, kResultsFields).get());
    pushBodies(L, bodies, 3);
    return 1;
}

int PhysicsWorldQuery2DBinding::queryRect(lua_State* L) {
    PhysicsWorld2D& world = PhysicsWorld2DBinding::check(L);
    const auto rect = lua::Stack::read<haylen::math::Rect2D>(L, 2);
    std::vector<Body2D> bodies;
    world.queryRect(rect, bodies, readFilter(L, 3, false, kResultsFields).get());
    pushBodies(L, bodies, 3);
    return 1;
}

// Lists the bodies at a point with `pick(point[, options])`, each once and nearest first, where the option `radius` finds thin bodies near the point too, such as under a finger.
int PhysicsWorldQuery2DBinding::pick(lua_State* L) {
    PhysicsWorld2D& world = PhysicsWorld2DBinding::check(L);
    const auto point = lua::Stack::read<haylen::math::Vec2>(L, 2);
    float radius = 0.0F;
    Filter filter;
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        const lua::Options fields(L, 3, {kPickFields, kFilterFields, kResultsFields});
        fields.read("radius", radius);
        readFilterFields(L, 3, fields, filter, false);
    }

    std::vector<Body2D> bodies;
    world.pick(point, radius, bodies, filter.get());
    pushBodies(L, bodies, 3);
    return 1;
}

// Bounces a ray with `bounceRay(ray, bounces[, filter])` and returns the hits of the bounces and the point where the path ends. The distance and the fraction of each hit measure the whole path up to it.
int PhysicsWorldQuery2DBinding::bounceRay(lua_State* L) {
    PhysicsWorld2D& world = PhysicsWorld2DBinding::check(L);
    const auto& ray = lua::Userdata::check<haylen::math::Ray2D>(L, 2);
    luaL_argcheck(L, std::isfinite(ray.length), 2, "the ray must have an end");
    const auto bounces = lua::Stack::read<int>(L, 3);
    const Filter filter = readFilter(L, 4, true);

    // The bounce follows the surfaces of the hits, and the hits of the world wait beside them for their bodies.
    std::vector<RaycastHit2D> found;
    std::vector<haylen::math::RayHit2D> legs;
    // clang-format off
    const haylen::math::Ray2D last = haylen::math::Raycast2D::bounce(ray, bounces, [&world, &filter, &found](const haylen::math::Ray2D& leg) -> std::optional<haylen::math::RayHit2D> {
        const std::optional<RaycastHit2D> hit = world.raycast(leg, filter.get());
        if (!hit) {
            return std::nullopt;
        }

        found.push_back(*hit);
        return hit->hit;
    }, legs);
    // clang-format on

    haylen::math::Vec2 legStart = ray.origin;
    float traveled = 0.0F;
    lua_createtable(L, static_cast<int>(found.size()), 0);
    for (std::size_t index = 0; index < found.size(); ++index) {
        record(L, legStart, found[index].hit.point, found[index]);
        legStart = found[index].hit.point;
        traveled += found[index].hit.distance;
        RaycastHit2D along = found[index];
        along.hit.distance = traveled;
        along.hit.fraction = ray.fractionAt(traveled);
        pushHit(L, 1, along);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    const haylen::math::Vec2 end = last.getEndPoint();
    if (found.empty() || end != found.back().hit.point) {
        record(L, last.origin, end, std::nullopt);
    }

    lua::Stack::push(L, end);
    return 2;
}

// Casts a fan of rays with `rayFan(origin, angle, spread, count, length[, filter])`. Each entry is the hit of one ray, or `false` when that ray hit nothing.
int PhysicsWorldQuery2DBinding::rayFan(lua_State* L) {
    PhysicsWorld2D& world = PhysicsWorld2DBinding::check(L);
    const auto origin = lua::Stack::read<haylen::math::Vec2>(L, 2);
    const auto angle = lua::Stack::read<float>(L, 3);
    const auto spread = lua::Stack::read<float>(L, 4);
    const auto count = lua::Stack::read<std::size_t>(L, 5);
    const auto length = lua::Stack::read<float>(L, 6);
    luaL_argcheck(L, std::isfinite(length), 6, "the length must be finite");
    const Filter filter = readFilter(L, 7, true);

    // The fan hands each ray to the cast, which records it with its hit.
    std::vector<std::optional<RaycastHit2D>> results;
    // clang-format off
    haylen::math::Raycast2D::fan(origin, angle, spread, count, length, [&](const haylen::math::Ray2D& ray) {
        std::optional<RaycastHit2D> hit = world.raycast(ray, filter.get());
        record(L, ray.origin, ray.getEndPoint(), hit);
        return hit;
    }, results);
    // clang-format on

    lua_createtable(L, static_cast<int>(results.size()), 0);
    for (std::size_t index = 0; index < results.size(); ++index) {
        if (results[index]) {
            pushHit(L, 1, *results[index]);
        } else {
            lua_pushboolean(L, 0);
        }

        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Casts every ray of a batch with `raycastBatch(batch[, filter])`, spread over the job system, whose filter takes no `accept` function.
int PhysicsWorldQuery2DBinding::raycastBatch(lua_State* L) {
    PhysicsWorld2D& world = PhysicsWorld2DBinding::check(L);
    RayBatch2D& batch = lua::Userdata::check<RayBatch2D>(L, 2);
    const Filter filter = readFilter(L, 3, false);
    world.raycastBatch(batch, filter.get());

    // The batch keeps the world that cast it, which hands its bodies to Lua.
    lua_pushvalue(L, 1);
    lua_setiuservalue(L, 2, 1);
    for (std::size_t index = 0; index < batch.size(); ++index) {
        const haylen::math::Ray2D& ray = batch.getRay(index);
        record(L, ray.origin, std::isfinite(ray.length) ? ray.getEndPoint() : ray.origin, batch.getHit(index));
    }

    return 0;
}

// Casts a batch on the workers with `raycastBatchAsync(batch[, filter])`, whose filter also takes `owner` and `cancel`, and returns a promise that resolves with the batch once every ray is cast. A world destroyed before the casts reach the frame thread rejects the promise with the code `cancelled`, since the hits name bodies of a world that is gone.
int PhysicsWorldQuery2DBinding::raycastBatchAsync(lua_State* L) {
    PhysicsWorld2D& world = PhysicsWorld2DBinding::check(L);
    const std::weak_ptr<PhysicsWorld2D> held = lua::Userdata::checkShared<PhysicsWorld2D>(L, 1);
    const std::shared_ptr<RayBatch2D>& batch = lua::Userdata::checkShared<RayBatch2D>(L, 2);
    const Filter filter = readFilter(L, 3, false, lua::Promise::kTieOptions);
    lua::Cancellation::check(L, 3);
    const lua::Promise promise(lua::Runtime::getEngine(L));
    const auto owner = std::make_shared<lua::Reference>(L, 2);
    const std::function<void(lua_State*)> pushBatch = [owner](lua_State* state) { owner->push(state); };
    const haylen::core::Failure destroyed{.code = "cancelled", .message = "The call \"world:raycastBatchAsync\" was cancelled because its world was destroyed."};
    // clang-format off
    world.raycastBatchAsync(batch, filter.get(), [promise, pushBatch, destroyed, held] {
        const std::shared_ptr<PhysicsWorld2D> cast = held.lock();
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

// Predicts a throw with `predictPath(position, velocity[, options])` and returns the list of points and the hit or `nil`, whose options take `steps`, `step`, `radius`, `gravityScale` and `linearDamping` with the `mask`, `sensors` and `ignore` of a filter.
int PhysicsWorldQuery2DBinding::predictPath(lua_State* L) {
    PhysicsWorld2D& world = PhysicsWorld2DBinding::check(L);
    haylen::physics2d::PathPredictor2D::Options options{.step = static_cast<float>(lua::Runtime::getEngine(L).getClock().getFixedStep())};
    if (!lua_isnoneornil(L, 4)) {
        luaL_checktype(L, 4, LUA_TTABLE);
        const lua::Options fields(L, 4, {kPredictFields, kFilterFields});
        fields.read("steps", options.steps);
        fields.read("step", options.step);
        fields.read("radius", options.radius);
        fields.read("gravityScale", options.gravityScale);
        fields.read("linearDamping", options.linearDamping);
        Filter filter;
        readFilterFields(L, 4, fields, filter, false);
        options.mask = filter.mask;
        options.sensors = filter.sensors;
        options.ignore = std::move(filter.ignore);
    }

    const auto position = lua::Stack::read<haylen::math::Vec2>(L, 2);
    const auto velocity = lua::Stack::read<haylen::math::Vec2>(L, 3);
    const haylen::physics2d::PathPredictor2D::Path path = haylen::physics2d::PathPredictor2D::predict(world, position, velocity, options);
    lua::Stack::push(L, path.points);
    pushResult(L, path.hit);
    return 2;
}

int PhysicsWorldQuery2DBinding::isDebuggingRays(lua_State* L) {
    static_cast<void>(PhysicsWorld2DBinding::check(L));
    lua_getiuservalue(L, 1, 1);
    lua::Stack::push(L, lua_getfield(L, -1, "rayDebug") == LUA_TUSERDATA);
    return 1;
}

// Turns ray recording on or off with `world.debugRays = enabled`, which keeps a recorder in the world state table while on.
int PhysicsWorldQuery2DBinding::setDebuggingRays(lua_State* L) {
    static_cast<void>(PhysicsWorld2DBinding::check(L));
    const bool enabled = lua::Stack::read<bool>(L, 3);
    lua_getiuservalue(L, 1, 1);
    const bool active = lua_getfield(L, -1, "rayDebug") == LUA_TUSERDATA;
    lua_pop(L, 1);

    if (enabled == active) {
        return 0;
    }

    if (enabled) {
        lua::Userdata::emplace<haylen::physics2d::RayDebugDraw2D>(L);
    } else {
        lua_pushnil(L);
    }

    lua_setfield(L, -2, "rayDebug");
    return 0;
}

// Draws the rays recorded since the last call with `debugDrawRays([order])` and clears them.
int PhysicsWorldQuery2DBinding::debugDrawRays(lua_State* L) {
    static_cast<void>(PhysicsWorld2DBinding::check(L));
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    haylen::graphics2d::DebugDraw2D drawing(engine.getService<haylen::graphics2d::Renderer2D>(), *engine.getService<haylen::text::FontLibrary>().getDefaultFamily(), lua::TypeConverter2D::readDrawOrder(L, 2));
    lua_getiuservalue(L, 1, 1);
    if (lua_getfield(L, -1, "rayDebug") == LUA_TUSERDATA) {
        lua::Userdata::check<haylen::physics2d::RayDebugDraw2D>(L, -1).draw(drawing.getClient());
    }

    return 0;
}

std::size_t PhysicsWorldQuery2DBinding::readBatchIndex(lua_State* L, int index) {
    const auto position = lua::Stack::read<lua_Integer>(L, index);
    const RayBatch2D& batch = lua::Userdata::check<RayBatch2D>(L, 1);
    luaL_argcheck(L, position >= 1 && static_cast<std::size_t>(position) <= batch.size(), index, "the ray index is outside the batch");
    return static_cast<std::size_t>(position - 1);
}

// Makes a batch of rays of length zero with `newRayBatch([count])`.
int PhysicsWorldQuery2DBinding::newRayBatch(lua_State* L) {
    const std::size_t count = lua_isnoneornil(L, 1) ? std::size_t{0} : lua::Stack::read<std::size_t>(L, 1);
    auto batch = std::make_shared<RayBatch2D>();
    batch->resize(count);
    lua::Userdata::emplace<RayBatch2D>(L, std::move(batch));
    return 1;
}

int PhysicsWorldQuery2DBinding::batchSize(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<RayBatch2D>(L, 1).size());
    return 1;
}

int PhysicsWorldQuery2DBinding::setBatchSize(lua_State* L) {
    lua::Userdata::check<RayBatch2D>(L, 1).resize(lua::Stack::read<std::size_t>(L, 3));
    return 0;
}

int PhysicsWorldQuery2DBinding::isBatchCasting(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<RayBatch2D>(L, 1).isCasting());
    return 1;
}

// Sets a ray of the batch to a `Ray2D` with `setRay(index, ray)`, counting from 1.
int PhysicsWorldQuery2DBinding::batchSetRay(lua_State* L) {
    lua::Userdata::check<RayBatch2D>(L, 1).setRay(readBatchIndex(L, 2), lua::Userdata::check<haylen::math::Ray2D>(L, 3));
    return 0;
}

int PhysicsWorldQuery2DBinding::batchRay(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<RayBatch2D>(L, 1).getRay(readBatchIndex(L, 2)));
    return 1;
}

// Returns the hit table of a ray from the last cast with `hit(index)`, or `nil`.
int PhysicsWorldQuery2DBinding::batchHit(lua_State* L) {
    const std::optional<RaycastHit2D>& hit = lua::Userdata::check<RayBatch2D>(L, 1).getHit(readBatchIndex(L, 2));
    if (!hit || lua_getiuservalue(L, 1, 1) != LUA_TUSERDATA) {
        lua_pushnil(L);
        return 1;
    }

    pushHit(L, -1, *hit);
    return 1;
}

// Returns the body that a ray hit in the last cast with `body(index)`, or `nil`.
int PhysicsWorldQuery2DBinding::batchBody(lua_State* L) {
    const std::optional<RaycastHit2D>& hit = lua::Userdata::check<RayBatch2D>(L, 1).getHit(readBatchIndex(L, 2));
    if (!hit || lua_getiuservalue(L, 1, 1) != LUA_TUSERDATA) {
        lua_pushnil(L);
        return 1;
    }

    Physics2DBinding::push(L, -1, hit->body);
    return 1;
}

// Sets every ray from five floats each with `writeRays(buffer[, first])`, from the position `first` of the buffer.
int PhysicsWorldQuery2DBinding::batchWriteRays(lua_State* L) {
    RayBatch2D& batch = lua::Userdata::check<RayBatch2D>(L, 1);
    const std::span<const float> values = lua::Userdata::check<haylen::core::FloatBuffer>(L, 2).getValues();
    const lua_Integer first = luaL_optinteger(L, 3, 1);
    luaL_argcheck(L, first >= 1 && static_cast<std::size_t>(first) <= values.size() + 1, 3, "the first position is outside the buffer");
    batch.writeRays(values.subspan(static_cast<std::size_t>(first - 1)));
    return 0;
}

// Copies the hit of every ray into six floats each with `readHits(buffer[, first])`, from the position `first` of the buffer.
int PhysicsWorldQuery2DBinding::batchReadHits(lua_State* L) {
    const RayBatch2D& batch = lua::Userdata::check<RayBatch2D>(L, 1);
    const std::span<float> values = lua::Userdata::check<haylen::core::FloatBuffer>(L, 2).getValues();
    const lua_Integer first = luaL_optinteger(L, 3, 1);
    luaL_argcheck(L, first >= 1 && static_cast<std::size_t>(first) <= values.size() + 1, 3, "the first position is outside the buffer");
    batch.readHits(values.subspan(static_cast<std::size_t>(first - 1)));
    return 0;
}

// Draws one ray with `drawRay(from, to[, hit[, order]])`, where `hit` is a hit table of any cast, or `nil` or `false` for a miss.
int PhysicsWorldQuery2DBinding::drawRay(lua_State* L) {
    const auto from = lua::Stack::read<haylen::math::Vec2>(L, 1);
    const auto to = lua::Stack::read<haylen::math::Vec2>(L, 2);
    std::optional<haylen::physics2d::RayDebugDraw2D::Hit> hit;
    if (lua_istable(L, 3)) {
        haylen::physics2d::RayDebugDraw2D::Hit mark;
        const lua::Options fields = lua::Options::unchecked(L, 3);
        fields.read("point", mark.point);
        fields.read("normal", mark.normal);
        hit = mark;
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    haylen::graphics2d::DebugDraw2D drawing(engine.getService<haylen::graphics2d::Renderer2D>(), *engine.getService<haylen::text::FontLibrary>().getDefaultFamily(), lua::TypeConverter2D::readDrawOrder(L, 4));
    haylen::physics2d::RayDebugDraw2D::drawRay(drawing.getClient(), from, to, hit);
    return 0;
}

void PhysicsWorldQuery2DBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newRayBatch", &lua::Binding::native<&newRayBatch>},
        {"drawRay", &lua::Binding::native<&drawRay>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

void PhysicsWorldQuery2DBinding::install(lua_State* L) {
    lua::ClassBuilder<RayBatch2D>(L).property("size", &lua::Binding::native<&batchSize>, &lua::Binding::native<&setBatchSize>).property("casting", &lua::Binding::native<&isBatchCasting>).function("setRay", &lua::Binding::native<&batchSetRay>).function("ray", &lua::Binding::native<&batchRay>).function("hit", &lua::Binding::native<&batchHit>).function("body", &lua::Binding::native<&batchBody>).function("writeRays", &lua::Binding::native<&batchWriteRays>).function("readHits", &lua::Binding::native<&batchReadHits>).install();
    lua::ClassBuilder<haylen::physics2d::RayDebugDraw2D>(L).install();
}

} // namespace haylen::lua::physics2d
