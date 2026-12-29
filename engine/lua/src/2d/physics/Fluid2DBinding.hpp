#pragma once

#include <array>
#include <string_view>

struct lua_State;

namespace haylen::physics2d {
class Fluid2D;
}

namespace haylen::lua::physics2d {

// Installs the `Fluid2D` class of `haylen.physics2d`, whose particles come out in bulk into float buffers or lists and draw as metaballs without a call per particle.
class Fluid2DBinding final {
  public:
    static void install(lua_State* L);

    // The method `world:addFluid`, which takes the world at index 1.
    static int addFluid(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 13> kFluidFields{"radius", "smoothingRadius", "density", "friction", "restitution", "viscosity", "iterations", "gravityScale", "maxLinearSpeed", "maxParticles", "category", "mask", "group"};
    static constexpr std::array<std::string_view, 5> kDrawFields{"radius", "color", "outlineColor", "outlineWidth", "threshold"};

    // The metaballs of a fluid are this many smoothing radii wide unless its draw call names their radius.
    static constexpr float kBallRadius = 0.6F;

    [[nodiscard]] static haylen::physics2d::Fluid2D& check(lua_State* L);

    // Writes two values per particle into the float buffer at index 2 from the position at index 3, or into the list at index 2 or a new one, clearing the entries after them, and leaves it on top.
    static int pushPairs(lua_State* L, bool velocities);

    static int spawn(lua_State* L);
    static int fill(lua_State* L);
    static int removeParticle(lua_State* L);
    static int clear(lua_State* L);
    static int readPositions(lua_State* L);
    static int readVelocities(lua_State* L);
    static int draw(lua_State* L);
    static int count(lua_State* L);
    static int radius(lua_State* L);
    static int stepTime(lua_State* L);
};

} // namespace haylen::lua::physics2d
