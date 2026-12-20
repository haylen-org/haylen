#pragma once

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <string_view>

#include "3d/physics/ScriptedHelper3D.hpp"
#include "haylen/3d/physics/GltfPhysics3D.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua {

template <> struct Type<lua::physics3d::ScriptedHelper3D<haylen::physics3d::GltfPhysics3D>> {
    static constexpr const char* kName = "haylen.GltfPhysics3D";
    using Storage = lua::physics3d::ScriptedHelper3D<haylen::physics3d::GltfPhysics3D>;
};

} // namespace haylen::lua

namespace haylen::lua::physics3d {

// Installs the `GltfPhysics3D` class of `haylen.physics3d`, the bodies, triggers and joints that a glTF document describes, added to a world.
class GltfPhysics3DBinding final {
  public:
    static void install(lua_State* L);

    // The method `world:addGltf(document, options)` of `PhysicsWorld3D`, whose physics keeps its world and its document alive.
    static int addGltf(lua_State* L);

  private:
    using ScriptedPhysics = ScriptedHelper3D<haylen::physics3d::GltfPhysics3D>;
    using Physics = haylen::physics3d::GltfPhysics3D;

    // The places in the user value of a physics, a table that keeps the world object and the document object.
    static constexpr int kWorldSlot = 1;
    static constexpr int kDocumentSlot = 2;

    static constexpr std::array<std::string_view, 3> kOptionFields{"scene", "position", "rotation"};

    // Returns the physics at index 1, and raises an error once it or its world was destroyed.
    [[nodiscard]] static Physics& check(lua_State* L);

    // Reads the index of the object table of the document at index, such as a node or a scene, and raises an error for another value.
    [[nodiscard]] static std::size_t readIndex(lua_State* L, int index, const char* what);

    // Pushes the table of the node of the document of the physics at index 1.
    static void pushNode(lua_State* L, std::size_t node);

    static int body(lua_State* L);
    static int joint(lua_State* L);
    static int getBodies(lua_State* L);
    static int getJoints(lua_State* L);
    static int destroy(lua_State* L);
    static int isValid(lua_State* L);
};

} // namespace haylen::lua::physics3d
