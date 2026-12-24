#pragma once

#include <lua.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <span>

#include "haylen/3d/particles/ParticleEmitter3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua {

template <> struct Type<haylen::particles3d::ParticleEmitter3D> {
    static constexpr const char* kName = "haylen.ParticleEmitter3D";
    using Storage = std::shared_ptr<haylen::particles3d::ParticleEmitter3D>;
};

} // namespace haylen::lua

namespace haylen::lua::particles3d {

// Installs the `ParticleEmitter3D` class of `haylen.particles3d`.
class ParticleEmitter3DBinding final {
  public:
    // What `emitter:on` listens to.
    enum class Event : std::uint8_t {
        Observed,
    };

    static void install(lua_State* L);

  private:
    // Emits the particles at once with `emitter:burst(count)`.
    static int burst(lua_State* L);
    static int configure(lua_State* L);
    static int getConfig(lua_State* L);

    // Moves an attractor of the options with `emitter:setAttractor(index, position)`, which counts from one like the list.
    static int setAttractor(lua_State* L);

    // Describes the live particle at an index from 1 to the count as `{position, velocity, age, lifetime, width, height, rotation, color}`.
    static int particle(lua_State* L);

    // Lists the places of the live particles, or copies the `x`, `y` and `z` of each one into a float buffer with `readPositions(buffer[, first])` and returns how many particles fit.
    static int positions(lua_State* L);
    static int readPositions(lua_State* L);

    // Hears what the observers of the action `event` saw with `emitter:on('observed', listener[, {owner}])`, once for each update that saw something.
    static int on(lua_State* L);

    // Pushes the list of what one update saw as tables `{name, position, velocity, age}`.
    static void pushObservations(lua_State* L, std::span<const haylen::particles3d::ParticleEmitter3D::Observation> observations);
};

} // namespace haylen::lua::particles3d

namespace haylen::core {

template <> struct EnumNames<lua::particles3d::ParticleEmitter3DBinding::Event> : EnumTable<lua::particles3d::ParticleEmitter3DBinding::Event> {
    static constexpr std::array<Entry, 1> kNames{{{"observed", Value::Observed}}};
};

} // namespace haylen::core
