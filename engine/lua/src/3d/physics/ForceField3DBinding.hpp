#pragma once

#include <lua.hpp>

#include <array>
#include <optional>
#include <string_view>
#include <vector>

#include "3d/physics/ScriptedHelper3D.hpp"
#include "haylen/3d/physics/Explosion3D.hpp"
#include "haylen/3d/physics/ForceField3D.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::lua {

template <> struct Type<lua::physics3d::ScriptedHelper3D<haylen::physics3d::ForceField3D>> {
    static constexpr const char* kName = "haylen.ForceField3D";
    using Storage = lua::physics3d::ScriptedHelper3D<haylen::physics3d::ForceField3D>;
};

} // namespace haylen::lua

namespace haylen::lua::physics3d {

// Installs the `ForceField3D` class of `haylen.physics3d`, areas that pull, push, swirl, blow and float the bodies inside them before every step, and the method `world:explode` of `PhysicsWorld3D`.
class ForceField3DBinding final {
  public:
    static void install(lua_State* L);

    // The methods `world:addForceField` and `world:explode` of `PhysicsWorld3D`, whose fields keep their world alive.
    static int addForceField(lua_State* L);
    static int explode(lua_State* L);

  private:
    using ScriptedField = ScriptedHelper3D<haylen::physics3d::ForceField3D>;
    using Options = haylen::physics3d::ForceField3D::Options;

    static constexpr std::array<std::string_view, 22> kFieldFields{"kind", "position", "rotation", "radius", "size", "strength", "direction", "falloff", "minDistance", "acceleration", "replaceGravity", "linearDrag", "angularDrag", "airDrag", "density", "flow", "waves", "flowMap", "flowMapColumns", "exclusions", "mask", "enabled"};
    static constexpr std::array<std::string_view, 4> kExclusionFields{"body", "position", "rotation", "size"};
    static constexpr std::array<std::string_view, 6> kExplosionFields{"center", "radius", "impulse", "falloff", "occlusion", "mask"};

    // Returns the field at index 1, and raises an error once its world was destroyed.
    [[nodiscard]] static haylen::physics3d::ForceField3D& check(lua_State* L);

    // A property that reads an option of the field, or changes it through `ForceField3D::setOptions`.
    template <auto Field> static int getOption(lua_State* L);
    template <auto Field, typename Value> static int setOption(lua_State* L);
    // Reads the waves, the flow map and the exclusions of water from the options table at the index.
    static void readWater(lua_State* L, int index, const lua::Options& fields, Options& options);

    // Read the flow map and the exclusions from the value at the index. The field itself checks the body of an exclusion.
    [[nodiscard]] static std::vector<haylen::math::Vec2> readFlowMap(lua_State* L, int index);
    [[nodiscard]] static std::vector<haylen::physics3d::ForceField3D::Exclusion> readExclusions(lua_State* L, int index);
    static int setFlowMap(lua_State* L);
    static int getExclusions(lua_State* L);
    static int setExclusions(lua_State* L);
    static int getWaves(lua_State* L);
    static int setWaves(lua_State* L);
    static int getTime(lua_State* L);
    static int setTime(lua_State* L);
    static int getSurface(lua_State* L);
    static int contains(lua_State* L);
    static int getExclusionBoxes(lua_State* L);
    static int getMask(lua_State* L);
    static int setMask(lua_State* L);
    static int getBounds(lua_State* L);
    static int getBodyCount(lua_State* L);
    static int isValid(lua_State* L);
    static int destroy(lua_State* L);
};

} // namespace haylen::lua::physics3d
