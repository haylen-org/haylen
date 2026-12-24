#pragma once

#include <array>
#include <string_view>

#include "haylen/2d/physics/Ragdoll2D.hpp"

struct lua_State;

namespace haylen::lua::physics2d {

// Installs the `Rope2D` and `Ragdoll2D` classes of `haylen.physics2d`, which build groups of bodies and joints in a world.
class Assembly2DBinding final {
  public:
    static void install(lua_State* L);

    // The methods `world:addRope`, `world:addBridge` and `world:addRagdoll`, which take the world at index 1.
    static int addRope(lua_State* L);
    static int addBridge(lua_State* L);
    static int addRagdoll(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 17> kRopeFields{"start", "end", "segments", "thickness", "density", "friction", "linearDamping", "angularDamping", "planks", "pinStart", "pinEnd", "limitLength", "startBody", "endBody", "category", "mask", "group"};
    static constexpr std::array<std::string_view, 9> kRagdollFields{"position", "height", "density", "friction", "stiffness", "category", "mask", "group", "linearVelocity"};

    static void pushWorld(lua_State* L);
    static int createRope(lua_State* L, bool bridge);

    static int ropeBodies(lua_State* L);
    static int ropeJoints(lua_State* L);
    static int ropeSegments(lua_State* L);
    static int ropePoints(lua_State* L);
    static int ropeDestroy(lua_State* L);
    static int ropeValid(lua_State* L);
    static int ropeSegmentLength(lua_State* L);

    // Reads the name of the part at index 2, and raises `unknown ragdoll part` for another one.
    [[nodiscard]] static haylen::physics2d::Ragdoll2D::Part readPart(lua_State* L);
    static int ragdollBody(lua_State* L);
    static int ragdollJoint(lua_State* L);
    static int ragdollBodies(lua_State* L);
    static int ragdollJoints(lua_State* L);
    static int ragdollDestroy(lua_State* L);
    static int ragdollValid(lua_State* L);
    static int ragdollMass(lua_State* L);
};

} // namespace haylen::lua::physics2d
