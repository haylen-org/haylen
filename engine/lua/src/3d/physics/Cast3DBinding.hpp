#pragma once

#include <lua.hpp>

#include <array>
#include <optional>
#include <string_view>

#include "3d/physics/ScriptedHelper3D.hpp"
#include "haylen/3d/physics/Raycast3D.hpp"
#include "haylen/3d/physics/ShapeCast3D.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua {

template <> struct Type<lua::physics3d::ScriptedHelper3D<haylen::physics3d::Raycast3D>> {
    static constexpr const char* kName = "haylen.Raycast3D";
    using Storage = lua::physics3d::ScriptedHelper3D<haylen::physics3d::Raycast3D>;
};

template <> struct Type<lua::physics3d::ScriptedHelper3D<haylen::physics3d::ShapeCast3D>> {
    static constexpr const char* kName = "haylen.ShapeCast3D";
    using Storage = lua::physics3d::ScriptedHelper3D<haylen::physics3d::ShapeCast3D>;
};

} // namespace haylen::lua

namespace haylen::lua::physics3d {

// Installs the `Raycast3D` and `ShapeCast3D` classes of `haylen.physics3d`: a ray and a shape that their world casts after every step in C++, whose hit the app reads without a call for each step.
class Cast3DBinding final {
  public:
    static void install(lua_State* L);

    // The methods `world:addRaycast` and `world:addShapeCast` of `PhysicsWorld3D`, whose casts keep their world alive.
    static int addRaycast(lua_State* L);
    static int addShapeCast(lua_State* L);

  private:
    using Raycast3D = ScriptedHelper3D<haylen::physics3d::Raycast3D>;
    using ShapeCast3D = ScriptedHelper3D<haylen::physics3d::ShapeCast3D>;

    static constexpr std::array<std::string_view, 5> kRayFields{"body", "origin", "direction", "length", "enabled"};
    static constexpr std::array<std::string_view, 6> kShapeFields{"body", "shape", "position", "rotation", "motion", "enabled"};

    // Returns the cast at index 1, and raises an error once its world was destroyed.
    template <typename Cast> [[nodiscard]] static Cast& check(lua_State* L);

    // Reads the body that the cast moves with, at the field `body` of the options at index.
    [[nodiscard]] static std::optional<haylen::physics3d::Body3D> readBody(lua_State* L, int index);

    // A property that reads a field of the options of the cast.
    template <typename Cast, auto Field> static int getOption(lua_State* L);

    // A property that writes a setter of the cast with the value after the key.
    template <typename Cast, auto Setter, typename Value> static int setOption(lua_State* L);

    // Pushes the hit of the cast at index 1 with the bodies of its world, or `nil`.
    template <typename Cast> static int getHit(lua_State* L);
    template <typename Cast> static int update(lua_State* L);
    template <typename Cast> static int destroy(lua_State* L);
    template <typename Cast> static int isValid(lua_State* L);
    template <typename Cast> static int getMask(lua_State* L);
    template <typename Cast> static int setMask(lua_State* L);
    template <typename Cast> static int getIgnore(lua_State* L);
    template <typename Cast> static int setIgnore(lua_State* L);
    static int getRay(lua_State* L);
    static int getShape(lua_State* L);
    static int setShape(lua_State* L);
};

} // namespace haylen::lua::physics3d
