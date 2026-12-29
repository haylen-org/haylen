#pragma once

#include <lua.hpp>

#include <array>
#include <string_view>

#include "3d/physics/ScriptedHelper3D.hpp"
#include "haylen/3d/physics/Grabber3D.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua {

template <> struct Type<lua::physics3d::ScriptedHelper3D<haylen::physics3d::Grabber3D>> {
    static constexpr const char* kName = "haylen.Grabber3D";
    using Storage = lua::physics3d::ScriptedHelper3D<haylen::physics3d::Grabber3D>;
};

} // namespace haylen::lua

namespace haylen::lua::physics3d {

// Installs the `Grabber3D` class of `haylen.physics3d`, a hand that drags dynamic bodies with a mouse, a finger or a controller.
class Grabber3DBinding final {
  public:
    static void install(lua_State* L);

    // The method `world:addGrabber` of `PhysicsWorld3D`, whose grabbers keep their world alive.
    static int addGrabber(lua_State* L);

  private:
    using ScriptedGrabber = ScriptedHelper3D<haylen::physics3d::Grabber3D>;
    using Options = haylen::physics3d::Grabber3D::Options;

    static constexpr std::array<std::string_view, 3> kGrabberFields{"strength", "spring", "mask"};
    static constexpr std::array<std::string_view, 2> kSpringFields{"frequency", "damping"};

    // Returns the grabber at index 1, and raises an error once its world was destroyed.
    [[nodiscard]] static haylen::physics3d::Grabber3D& check(lua_State* L);

    // Reads `{frequency, damping}` over the spring, so a table that lacks a key keeps its value.
    [[nodiscard]] static haylen::physics3d::Grabber3D::Spring readSpring(lua_State* L, int index, haylen::physics3d::Grabber3D::Spring spring);
    static int getSpring(lua_State* L);
    static int setSpring(lua_State* L);

    static int grab(lua_State* L);
    static int moveTo(lua_State* L);
    static int release(lua_State* L);
    static int destroy(lua_State* L);
    static int isValid(lua_State* L);
    static int isHolding(lua_State* L);
    static int getBody(lua_State* L);
    static int getHandle(lua_State* L);
    static int getTarget(lua_State* L);
    template <auto Field> static int getOption(lua_State* L);
    template <auto Field> static int setOption(lua_State* L);
    static int getMask(lua_State* L);
    static int setMask(lua_State* L);
};

} // namespace haylen::lua::physics3d
