#pragma once

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "2d/physics/ScriptedHandle.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/ContactEvent2D.hpp"
#include "haylen/2d/physics/Joint2D.hpp"
#include "haylen/2d/physics/Shape.hpp"
#include "haylen/2d/physics/World2D.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/ScriptedStepHooks.hpp"

namespace haylen::lua {

template <> struct Type<haylen::physics2d::World2D> {
    static constexpr const char* kName = "haylen.World2D";
    using Storage = std::shared_ptr<haylen::physics2d::World2D>;
};

template <> struct Type<lua::ScriptedStepHooks<haylen::physics2d::World2D::StepPhase>> {
    static constexpr const char* kName = "haylen.StepHooks2D";
    using Storage = lua::ScriptedStepHooks<haylen::physics2d::World2D::StepPhase>;
};

template <> struct Type<lua::physics2d::ScriptedHandle<haylen::physics2d::Body2D>> {
    static constexpr const char* kName = "haylen.Body2D";
    using Storage = lua::physics2d::ScriptedHandle<haylen::physics2d::Body2D>;
};

template <> struct Type<lua::physics2d::ScriptedHandle<haylen::physics2d::Shape>> {
    static constexpr const char* kName = "haylen.Shape2D";
    using Storage = lua::physics2d::ScriptedHandle<haylen::physics2d::Shape>;
};

template <> struct Type<lua::physics2d::ScriptedHandle<haylen::physics2d::Joint2D>> {
    static constexpr const char* kName = "haylen.Joint2D";
    using Storage = lua::physics2d::ScriptedHandle<haylen::physics2d::Joint2D>;
};

} // namespace haylen::lua

namespace haylen::lua::physics2d {

// Installs `haylen.physics2d` with the `World2D`, `Body2D`, `Shape2D` and `Joint2D` classes, and the ropes, ragdolls, vehicles, movers, grabbers, force fields, terrains, explosions, fractures and fluids built on them.
class Physics2DBinding final {
  public:
    static void install(lua_State* L);

    // Pushes a body, shape or joint handle that belongs to the Lua world object at `worldIndex`.
    // Pushes a contact as `{point, normal, speed, points, firstShape, secondShape}`, whose `point` is its first point, or `nil` without points, and whose `points` lists `{point, separation, normalImpulse, tangentImpulse}`.
    static void pushContact(lua_State* L, int worldIndex, const haylen::physics2d::ContactEvent2D& contact);

    // Sets the numbers of a contact on the table on top of the stack, `x`, `y`, `normalX`, `normalY` and `speed`, which allocates nothing on a table that held them before.
    static void setContactNumbers(lua_State* L, const haylen::physics2d::ContactEvent2D& contact);

    template <typename Handle> static void push(lua_State* L, int worldIndex, Handle handle) {
        const int owner = lua_absindex(L, worldIndex);
        lua::Userdata::emplace<ScriptedHandle<Handle>>(L, ScriptedHandle<Handle>{lua::Userdata::checkShared<haylen::physics2d::World2D>(L, owner), handle});
        lua_pushvalue(L, owner);
        lua_setiuservalue(L, -2, 1);
    }

    template <typename Handle> static void pushList(lua_State* L, int worldIndex, const std::vector<Handle>& handles) {
        const int owner = lua_absindex(L, worldIndex);
        lua_createtable(L, static_cast<int>(handles.size()), 0);
        for (std::size_t index = 0; index < handles.size(); ++index) {
            push(L, owner, handles[index]);
            lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
        }
    }

  private:
    static constexpr std::array<std::string_view, 14> kWorldFields{"gravity", "pixelsPerMeter", "subSteps", "threads", "continuous", "sleepEnabled", "interpolate", "contactHertz", "contactDampingRatio", "contactPushSpeed", "maxSpeed", "restitutionThreshold", "hitThreshold", "owner"};

    // Worlds step on at most this many threads unless their options ask for more, because the solver gains little from more workers and slow cores hold it back.
    static constexpr int kDefaultThreads = 4;

    static void setNumber(lua_State* L, const char* name, float value);
    static void pushShapeOrNil(lua_State* L, int worldIndex, const haylen::physics2d::Shape& shape);
    static int newWorld(lua_State* L);
    static int open(lua_State* L);
};

} // namespace haylen::lua::physics2d
