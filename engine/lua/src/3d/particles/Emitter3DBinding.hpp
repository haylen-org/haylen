#pragma once

#include <array>
#include <string_view>

#include "haylen/3d/particles/Emitter3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::particles3d::Emitter3D> {
    static constexpr const char* kName = "haylen.Emitter3D";
    using Storage = haylen::particles3d::Emitter3D;
};

} // namespace haylen::lua

namespace haylen::lua::particles3d {

// Installs `haylen.particles3d` with the `Emitter3D` and `Trail3D` classes and the quad of the particle surface shader.
class Emitter3DBinding final {
  public:
    static void install(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 21> kFields{"maxParticles", "duration", "looping", "rate", "bursts", "shape", "radius", "size", "angle", "space", "lifetime", "speed", "gravity", "drag", "inheritVelocity", "startSize", "endSize", "rotation", "spin", "startColor", "endColor"};
    static constexpr std::array<std::string_view, 4> kBurstFields{"time", "count", "cycles", "interval"};

    static int open(lua_State* L);

    // Makes an emitter with `newEmitter(options[, seed])`, whose options take the fields of `particles3d::Emitter3D::Options` and whose bursts are tables `{time, count, cycles, interval}`.
    static int newEmitter(lua_State* L);
    [[nodiscard]] static haylen::particles3d::Emitter3D::Options readOptions(lua_State* L, int index, haylen::particles3d::Emitter3D::Options options);
    static void readOption(lua_State* L, std::string_view key, haylen::particles3d::Emitter3D::Options& options);
    static void readBursts(lua_State* L, haylen::particles3d::Emitter3D::Options& options);

    // Makes the quad that the particle surface shader draws each particle as with `newQuadMesh()`.
    static int newQuadMesh(lua_State* L);

    static int update(lua_State* L);
    static int burst(lua_State* L);
    static int clear(lua_State* L);
    static int restart(lua_State* L);
    static int setOptions(lua_State* L);

    // Makes the particles the copies of the batch of an instance with `emitter:writeTo(instance[, eye])`, sorted from the farthest to the eye when the eye is given.
    static int writeTo(lua_State* L);

    static int getPosition(lua_State* L);
    static int setPosition(lua_State* L);
    static int getRotation(lua_State* L);
    static int setRotation(lua_State* L);
    static int getEmitting(lua_State* L);
    static int setEmitting(lua_State* L);
    static int count(lua_State* L);
    static int alive(lua_State* L);
    static int cycleTime(lua_State* L);
};

} // namespace haylen::lua::particles3d
