#pragma once

#include <lua.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <string_view>

#include "haylen/3d/particles/ParticleEffect3D.hpp"

namespace haylen::particles3d {
class Particles3DPlugin;
}

namespace haylen::lua::particles3d {

// Installs `haylen.particles3d` with the classes of the bindings of its folder, from the emitters and their effects to the liquids and the cloths. The options of emitters and the effect files share the same fields.
class Particles3DBinding final {
  public:
    static void install(lua_State* L);

    // Pushes a loaded effect, which the asset loader of particle effects hands to Lua.
    static void pushEffect(lua_State* L, std::shared_ptr<haylen::particles3d::ParticleEffect3D> effect);

  private:
    static constexpr std::array<std::string_view, 1> kSeedFields{"seed"};

    [[nodiscard]] static haylen::particles3d::Particles3DPlugin& getPlugin(lua_State* L);

    // Reads the `seed` of the table at the index, or 0 without it.
    [[nodiscard]] static std::uint64_t readSeed(lua_State* L, int index);

    // Makes an emitter from an options table with `newEmitter(options)`, or from a loaded effect with `newEmitter(effect[, overrides])`.
    static int newEmitter(lua_State* L);

    // Makes a system from a loaded effect, composite or not, with `newSystem(effect[, {seed}])`.
    static int newSystem(lua_State* L);
    static int newTrail(lua_State* L);

    // The particles of the `particles3d` components of 3D nodes: `setEffect(component, effect)`, `setEmitter(component, options)`, `system(component)` and `emitter(component)`.
    static int setEffect(lua_State* L);
    static int setEmitter(lua_State* L);
    static int getSystem(lua_State* L);
    static int getEmitter(lua_State* L);

    // Returns where the emitters that ask for the GPU simulate with `support()`, a table with its `state`, `'supported'` or `'fallback'`, and the `reason` of the last one.
    static int support(lua_State* L);

    static int open(lua_State* L);
};

} // namespace haylen::lua::particles3d
