#pragma once

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <type_traits>
#include <vector>

#include "2d/physics/ScriptedHandle2D.hpp"
#include "haylen/2d/physics/Backend2D.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/ContactEvent2D.hpp"
#include "haylen/2d/physics/Joint2D.hpp"
#include "haylen/2d/physics/PhysicsCapabilities2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/lua/Userdata.hpp"
#include "physics/BodyValues.hpp"
#include "runtime/ScriptedStepHooks.hpp"

namespace haylen::lua {

template <> struct Type<haylen::physics2d::PhysicsWorld2D> {
    static constexpr const char* kName = "haylen.PhysicsWorld2D";
    using Storage = std::shared_ptr<haylen::physics2d::PhysicsWorld2D>;
};

template <> struct Type<lua::ScriptedStepHooks<haylen::physics2d::PhysicsWorld2D::StepPhase>> {
    static constexpr const char* kName = "haylen.StepHooks2D";
    using Storage = lua::ScriptedStepHooks<haylen::physics2d::PhysicsWorld2D::StepPhase>;
};

template <> struct Type<lua::physics2d::ScriptedHandle2D<haylen::physics2d::Body2D>> {
    static constexpr const char* kName = "haylen.Body2D";
    using Storage = lua::physics2d::ScriptedHandle2D<haylen::physics2d::Body2D>;
};

template <> struct Type<const haylen::physics2d::CollisionShape2D> {
    static constexpr const char* kName = "haylen.CollisionShape2D";
    using Storage = std::shared_ptr<const haylen::physics2d::CollisionShape2D>;
};

template <> struct Type<lua::physics2d::ScriptedHandle2D<haylen::physics2d::Joint2D>> {
    static constexpr const char* kName = "haylen.Joint2D";
    using Storage = lua::physics2d::ScriptedHandle2D<haylen::physics2d::Joint2D>;
};

} // namespace haylen::lua

namespace haylen::lua::physics2d {

// Installs `haylen.physics2d` with the `PhysicsWorld2D`, `Body2D`, `CollisionShape2D` and `Joint2D` classes, the ropes, ragdolls, vehicles, movers, grabbers, force fields, terrains, explosions, fractures and fluids built on them, and the bodies of the `body2d` components of 2D nodes.
class Physics2DBinding final {
  public:
    static void install(lua_State* L);

    // Pushes a contact as `{point, normal, speed, points, firstShape, secondShape}`, whose shapes are the indices of the children of compounds that touch, or `nil`, whose `point` is its first point, or `nil` without points, and whose `points` lists `{point, separation, normalImpulse, tangentImpulse}`.
    static void pushContact(lua_State* L, const haylen::physics2d::ContactEvent2D& contact);

    // Sets the numbers of a contact on the table on top of the stack, `x`, `y`, `normalX`, `normalY` and `speed`, which allocates nothing on a table that held them before.
    static void setContactNumbers(lua_State* L, const haylen::physics2d::ContactEvent2D& contact);

    // Pushes the capabilities of a backend as a table of booleans by their names.
    static void pushCapabilities(lua_State* L, const haylen::physics2d::PhysicsCapabilities2D& capabilities);

    // Pushes the index of a child of a compound counted from one, or `nil` for a body of another shape.
    static void pushChild(lua_State* L, std::optional<std::uint32_t> child);

    // Pushes a body or joint handle that belongs to the Lua world object at `worldIndex`, a live body always as the one value of `BodyValues`.
    template <typename Handle> static void push(lua_State* L, int worldIndex, Handle handle) {
        const int owner = lua_absindex(L, worldIndex);
        const std::shared_ptr<haylen::physics2d::PhysicsWorld2D>& world = lua::Userdata::checkShared<haylen::physics2d::PhysicsWorld2D>(L, owner);
        std::uint64_t serial = 0;
        if constexpr (std::is_same_v<Handle, haylen::physics2d::Body2D>) {
            serial = handle.isValid() ? world->getBodySerial(handle) : 0;
        }

        if (serial != 0 && lua::physics::BodyValues::push(L, owner, serial)) {
            return;
        }

        lua::Userdata::emplace<ScriptedHandle2D<Handle>>(L, ScriptedHandle2D<Handle>{world, handle});
        lua_pushvalue(L, owner);
        lua_setiuservalue(L, -2, 1);
        if (serial != 0) {
            lua::physics::BodyValues::keep(L, owner, serial);
        }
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
    static constexpr std::array<std::string_view, 13> kWorldFields{"gravity", "pixelsPerMeter", "subSteps", "threads", "continuous", "sleepEnabled", "interpolate", "contactSpring", "contactPushSpeed", "maxLinearSpeed", "restitutionThreshold", "hitThreshold", "backend"};

    static void setNumber(lua_State* L, const char* name, float value);
    static int world(lua_State* L);
    // Returns the backend that the option `backend` of the table at `options` names, or the selected backend without one. Throws as `BackendRegistry2D::get` does for a name that no backend has.
    [[nodiscard]] static std::shared_ptr<haylen::physics2d::Backend2D> readBackend(lua_State* L, int options);
    static int getBackends(lua_State* L);
    static int getCapabilities(lua_State* L);
    static int getCategory(lua_State* L);
    static int getCategories(lua_State* L);
    static int open(lua_State* L);
};

} // namespace haylen::lua::physics2d
