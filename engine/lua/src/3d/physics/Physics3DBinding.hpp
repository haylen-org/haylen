#pragma once

#include <lua.hpp>

#include <array>
#include <memory>
#include <optional>
#include <string_view>

#include "3d/physics/ScriptedBody3D.hpp"
#include "3d/physics/ScriptedWorldLink3D.hpp"
#include "haylen/3d/physics/Backend3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/3d/physics/PhysicsCapabilities3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/WorldState3D.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/lua/Type.hpp"
#include "runtime/ScriptedStepHooks.hpp"

namespace haylen::lua {

template <> struct Type<haylen::physics3d::PhysicsWorld3D> {
    static constexpr const char* kName = "haylen.PhysicsWorld3D";
    using Storage = std::shared_ptr<haylen::physics3d::PhysicsWorld3D>;
};

template <> struct Type<haylen::physics3d::WorldState3D> {
    static constexpr const char* kName = "haylen.WorldState3D";
    using Storage = haylen::physics3d::WorldState3D;
};

template <> struct Type<lua::physics3d::ScriptedBody3D> {
    static constexpr const char* kName = "haylen.Body3D";
    using Storage = lua::physics3d::ScriptedBody3D;
};

template <> struct Type<lua::ScriptedStepHooks<haylen::physics3d::PhysicsWorld3D::StepPhase>> {
    static constexpr const char* kName = "haylen.StepHooks3D";
    using Storage = lua::ScriptedStepHooks<haylen::physics3d::PhysicsWorld3D::StepPhase>;
};

template <> struct Type<lua::physics3d::ScriptedWorldLink3D> {
    static constexpr const char* kName = "haylen.WorldLink3D";
    using Storage = lua::physics3d::ScriptedWorldLink3D;
};

template <> struct Type<const haylen::physics3d::CollisionShape3D> {
    static constexpr const char* kName = "haylen.CollisionShape3D";
    using Storage = std::shared_ptr<const haylen::physics3d::CollisionShape3D>;
};

} // namespace haylen::lua

namespace haylen::lua::physics3d {

// Installs `haylen.physics3d` with the `PhysicsWorld3D` class, the worlds in meters that the selected backend simulates, the `Body3D` class of their bodies, the `Joint3D` class of their joints and the `CollisionShape3D` class of their collision shapes.
class Physics3DBinding final {
  public:
    static void install(lua_State* L);

    // The option that names the backend of a world, a shape or a template of soft bodies.
    static constexpr std::array<std::string_view, 1> kBackendFields{"backend"};

    // Pushes a body of the Lua world object at `worldIndex`, which the body keeps alive and keeps its data in.
    static void pushBody(lua_State* L, int worldIndex, const haylen::physics3d::Body3D& body);

    // Returns the registered backend of the name. Throws `std::invalid_argument` with the registered names when none has it.
    [[nodiscard]] static haylen::physics3d::Backend3D& findBackend(lua_State* L, std::string_view name);

    // Returns the backend that the `backend` of the options at the stack index names, or else `fallback`, which is the selected backend unless the call gives one.
    [[nodiscard]] static haylen::physics3d::Backend3D& readBackend(lua_State* L, int options, haylen::physics3d::Backend3D& fallback);
    [[nodiscard]] static haylen::physics3d::Backend3D& readBackend(lua_State* L, int options);

    // Pushes the capabilities of a backend as a table of booleans by their names.
    static void pushCapabilities(lua_State* L, const haylen::physics3d::PhysicsCapabilities3D& capabilities);

  private:
    static int world(lua_State* L);
    static int getBackends(lua_State* L);
    static int getCapabilities(lua_State* L);
    static int getCategory(lua_State* L);
    static int getCategories(lua_State* L);
    static int open(lua_State* L);
};

} // namespace haylen::lua::physics3d
