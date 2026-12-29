#pragma once

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/PhysicsQueryFilter3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/RayBatch3D.hpp"
#include "haylen/3d/physics/RaycastHit3D.hpp"
#include "haylen/3d/physics/ShapeHit3D.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/RayHit3D.hpp"

namespace haylen::lua {

template <> struct Type<haylen::physics3d::RayBatch3D> {
    static constexpr const char* kName = "haylen.RayBatch3D";
    using Storage = std::shared_ptr<haylen::physics3d::RayBatch3D>;
};

} // namespace haylen::lua

namespace haylen::lua::physics3d {

// Binds the queries of `physics3d::PhysicsWorld3D` as methods of `PhysicsWorld3D` and the `RayBatch3D` class. Hits cross into Lua as `{point, normal, distance, fraction, body, shape}` tables, and overlaps as `{body, point, normal, depth, shape}`, where `shape` counts the parts of a compound from one.
class PhysicsWorldQuery3DBinding final {
  public:
    static void install(lua_State* L);

    // Sets `newRayBatch` on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

    static int raycast(lua_State* L);
    static int raycastAny(lua_State* L);
    static int raycastAll(lua_State* L);
    static int castShape(lua_State* L);
    static int castShapeAny(lua_State* L);
    static int castShapeAll(lua_State* L);
    static int collideShape(lua_State* L);
    static int overlapShape(lua_State* L);
    static int queryPoint(lua_State* L);
    static int querySphere(lua_State* L);
    static int queryBox(lua_State* L);
    static int raycastBatch(lua_State* L);
    static int raycastBatchAsync(lua_State* L);

    // Pushes a hit of a cast with the handles of the world at `worldIndex`, or `nil` for no hit.
    static void pushHit(lua_State* L, int worldIndex, const std::optional<haylen::physics3d::RaycastHit3D>& hit);

    // Reads the filter keys `mask`, `sensors` and `ignore` of the table at index, which an option table of another reader may also hold.
    struct Filter {
        std::uint32_t mask = ~std::uint32_t{0};
        bool sensors = false;
        std::vector<haylen::physics3d::Body3D> ignore;

        [[nodiscard]] haylen::physics3d::PhysicsQueryFilter3D get() const noexcept {
            return {.mask = mask, .sensors = sensors, .ignore = ignore};
        }
    };
    static constexpr std::array<std::string_view, 3> kFilterFields{"mask", "sensors", "ignore"};
    static void readFilterFields(lua_State* L, int index, const lua::Options& fields, Filter& filter);

    // Reads the bodies of the key `ignore` from the value at the top of the stack, one body, a list of bodies or `nil` for none, and pushes such a list with the handles of the world at `worldIndex`.
    [[nodiscard]] static std::vector<haylen::physics3d::Body3D> readIgnored(lua_State* L);
    static void pushIgnored(lua_State* L, int worldIndex, const std::vector<haylen::physics3d::Body3D>& bodies);

  private:
    static constexpr std::array<std::string_view, 1> kShapeFields{"rotation"};
    static constexpr std::array<std::string_view, 1> kResultsFields{"results"};

    // Casts the segments that a function of another module follows through a world of physics, such as those of the arc of a teleport.
    class Segments final {
      public:
        static constexpr std::array<std::string_view, 3> kFilterFields = PhysicsWorldQuery3DBinding::kFilterFields;

        Segments(lua_State* L, haylen::physics3d::PhysicsWorld3D& value, int options);

        [[nodiscard]] std::optional<haylen::math::RayHit3D> operator()(const haylen::math::Ray3D& segment) const;

      private:
        haylen::physics3d::PhysicsWorld3D& world;
        Filter filter;
    };

    // The options of a shape query: its rotation and its filter.
    struct ShapeOptions {
        haylen::math::Quat rotation = haylen::math::Quat::identity();
        Filter filter;
    };

    [[nodiscard]] static Filter readFilter(lua_State* L, int index, std::span<const std::string_view> extra = {});
    [[nodiscard]] static ShapeOptions readShapeOptions(lua_State* L, int index, std::span<const std::string_view> extra = {});
    static int castRay(lua_State* L, bool any);
    static int castShapeOnce(lua_State* L, bool any);

    // Pushes the `results` of the options at the index, or a new table when the call names none, and returns its index. Once the call set the items from one to `count`, `endResults` clears the items after them.
    [[nodiscard]] static int beginResults(lua_State* L, int options, std::size_t count);
    static void endResults(lua_State* L, int table, std::size_t count);
    static void pushHits(lua_State* L, const std::vector<haylen::physics3d::RaycastHit3D>& hits, int options);
    static void pushBodies(lua_State* L, const std::vector<haylen::physics3d::Body3D>& bodies, int options);

    static int newRayBatch(lua_State* L);
    [[nodiscard]] static haylen::physics3d::RayBatch3D& checkBatch(lua_State* L, int index);
    [[nodiscard]] static std::size_t readBatchIndex(lua_State* L, int index);
    static int batchSize(lua_State* L);
    static int setBatchSize(lua_State* L);
    static int isBatchCasting(lua_State* L);
    static int batchSetRay(lua_State* L);
    static int batchRay(lua_State* L);
    static int batchHit(lua_State* L);
    static int batchBody(lua_State* L);
    static int batchWriteRays(lua_State* L);
    static int batchReadHits(lua_State* L);
};

} // namespace haylen::lua::physics3d
