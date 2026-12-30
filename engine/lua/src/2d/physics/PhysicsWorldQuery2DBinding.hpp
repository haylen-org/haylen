#pragma once

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/PhysicsQueryFilter2D.hpp"
#include "haylen/2d/physics/RayBatch2D.hpp"
#include "haylen/2d/physics/RaycastHit2D.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::lua::physics2d {

// Binds the queries and casts of `physics2d::PhysicsWorld2D` as methods of `PhysicsWorld2D`, the bounces and fans of rays over them, the prediction of a throw, the `RayBatch2D` class and the ray debug drawing. Hits cross into Lua as `{point, normal, distance, fraction, body, shape}` tables, whose `shape` is the index of the child of a compound that was hit, or nil.
class PhysicsWorldQuery2DBinding final {
  public:
    static void install(lua_State* L);

    // Sets `newRayBatch` and `drawRay` on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

    static int raycast(lua_State* L);
    static int raycastAny(lua_State* L);
    static int raycastAll(lua_State* L);
    static int castShape(lua_State* L);
    static int castShapeAny(lua_State* L);
    static int castShapeAll(lua_State* L);
    static int overlapShape(lua_State* L);
    static int queryPoint(lua_State* L);
    static int queryCircle(lua_State* L);
    static int queryRect(lua_State* L);
    static int pick(lua_State* L);
    static int bounceRay(lua_State* L);
    static int rayFan(lua_State* L);
    static int raycastBatch(lua_State* L);
    static int raycastBatchAsync(lua_State* L);
    static int predictPath(lua_State* L);
    static int isDebuggingRays(lua_State* L);
    static int setDebuggingRays(lua_State* L);
    static int debugDrawRays(lua_State* L);

    // Pushes a hit as `{point, normal, distance, fraction, body, shape}` with the handles of the world at `worldIndex`.
    static void pushHit(lua_State* L, int worldIndex, const haylen::physics2d::RaycastHit2D& hit);

    // The filter of a query as Lua gives it, which keeps the bodies to ignore while the query runs.
    struct Filter {
        std::uint32_t mask = ~std::uint32_t{0};
        bool sensors = false;
        std::vector<haylen::physics2d::Body2D> ignore;
        std::function<bool(const haylen::physics2d::RaycastHit2D&)> accept;

        [[nodiscard]] haylen::physics2d::PhysicsQueryFilter2D get() const {
            return {.mask = mask, .sensors = sensors, .ignore = ignore, .accept = accept};
        }
    };

    static constexpr std::array<std::string_view, 3> kFilterFields{"mask", "sensors", "ignore"};

    // Reads the keys of a filter of the options table at `index`, which `fields` checked, and the `accept` function of a cast, which stays on the stack while the cast runs and receives the hit tables of the world at index 1.
    static void readFilterFields(lua_State* L, int index, const lua::Options& fields, Filter& filter, bool casts);

    // Reads one body or a list of bodies at the index.
    [[nodiscard]] static std::vector<haylen::physics2d::Body2D> readBodies(lua_State* L, int index);

  private:
    struct ShapeOptions {
        float rotation = 0.0F;
        Filter filter;
    };

    static constexpr std::array<std::string_view, 1> kAcceptFields{"accept"};
    static constexpr std::array<std::string_view, 1> kShapeFields{"rotation"};
    static constexpr std::array<std::string_view, 1> kResultsFields{"results"};
    static constexpr std::array<std::string_view, 1> kPickFields{"radius"};
    static constexpr std::array<std::string_view, 5> kPredictFields{"steps", "step", "radius", "gravityScale", "linearDamping"};

    // Reads the filter at `index`, which takes `accept` for the casts and the keys of `extra` besides its own.
    [[nodiscard]] static Filter readFilter(lua_State* L, int index, bool casts, std::span<const std::string_view> extra = {});
    [[nodiscard]] static ShapeOptions readShapeOptions(lua_State* L, int index, std::span<const std::string_view> extra = {});
    static void pushResult(lua_State* L, const std::optional<haylen::physics2d::RaycastHit2D>& hit);

    // Pushes the table of a list, the `results` of the options at the index when the call gave them, which the list fills from position 1 and clears past its end.
    [[nodiscard]] static int beginResults(lua_State* L, int options, std::size_t count);
    static void endResults(lua_State* L, int table, std::size_t count);
    static void pushHits(lua_State* L, std::span<const haylen::physics2d::RaycastHit2D> hits, int options);
    static void pushBodies(lua_State* L, std::span<const haylen::physics2d::Body2D> bodies, int options);

    // Records a cast of the world at index 1 for `debugDrawRays` when `debugRays` is on.
    static void record(lua_State* L, haylen::math::Vec2 from, haylen::math::Vec2 to, const std::optional<haylen::physics2d::RaycastHit2D>& hit);

    [[nodiscard]] static int castRay(lua_State* L, bool any);
    [[nodiscard]] static int castShapeOnce(lua_State* L, bool any);

    static int newRayBatch(lua_State* L);
    static int batchSize(lua_State* L);
    static int setBatchSize(lua_State* L);
    static int isBatchCasting(lua_State* L);
    static int batchSetRay(lua_State* L);
    static int batchRay(lua_State* L);
    static int batchHit(lua_State* L);
    static int batchBody(lua_State* L);
    static int batchWriteRays(lua_State* L);
    static int batchReadHits(lua_State* L);
    [[nodiscard]] static std::size_t readBatchIndex(lua_State* L, int index);
    static int drawRay(lua_State* L);
};

} // namespace haylen::lua::physics2d
