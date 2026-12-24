#pragma once

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/Vehicle3D.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/nodes/Node.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::physics3d::Vehicle3D> {
    static constexpr const char* kName = "haylen.Vehicle3D";
    using Storage = haylen::physics3d::Vehicle3D;
};

} // namespace haylen::lua

namespace haylen::lua::physics3d {

// Installs the `Vehicle3D` class of `haylen.physics3d`, the handle of the `vehicle3d` component of a 3D node, and the function that finds the body of a `body3d` component, whose physics components build in the physics world of the world of their tree.
class Vehicle3DBinding final {
  public:
    static void install(lua_State* L);

    // Adds `vehicle` and `body` to the module table on the top of the stack.
    static void addFunctions(lua_State* L);

    // Keeps the physics world object at the index for the vehicles and bodies of the components that build in its world.
    static void addWorld(lua_State* L, int index);

    // Push the body or the joint, or nil once it is gone or while Lua holds no object of its physics world.
    static void pushBody(lua_State* L, const haylen::physics3d::Body3D& body);
    static void pushJoint(lua_State* L, const haylen::physics3d::Joint3D& joint);

    // Pushes the object of the physics world, or nil while Lua holds none, and returns whether it holds one.
    static bool pushWorldObject(lua_State* L, const haylen::physics3d::PhysicsWorld3D* world);

  private:
    // The physics world objects of the state, by the address of their world, held weakly, so a vehicle hands out its chassis with the world object of its tree.
    static constexpr const char* kWorlds = "haylen.attachedWorlds3D";

    static int create(lua_State* L);
    static int componentBody(lua_State* L);
    static int bodyNode(lua_State* L);

    [[nodiscard]] static haylen::physics3d::Vehicle3D& check(lua_State* L);
    // Pushes the world object of the tree of the vehicle, or throws when the tree has none.
    static void pushWorld(lua_State* L, const haylen::physics3d::Vehicle3D& vehicle);
    // Pushes the physics world object of the world of the tree of the node, or nil when Lua holds none.
    static void pushTreeWorld(lua_State* L, const haylen::nodes::Node& node);

    template <float haylen::physics3d::Vehicle3D::Input::* Member> static int getInput(lua_State* L);
    template <float haylen::physics3d::Vehicle3D::Input::* Member> static int setInput(lua_State* L);
    static int valid(lua_State* L);
    static int built(lua_State* L);
    static int rpm(lua_State* L);
    static int getGear(lua_State* L);
    static int setGear(lua_State* L);
    static int wheelCount(lua_State* L);
    static int wheel(lua_State* L);
    static int body(lua_State* L);
};

} // namespace haylen::lua::physics3d
