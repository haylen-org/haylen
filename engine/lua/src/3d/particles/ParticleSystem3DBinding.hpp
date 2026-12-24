#pragma once

#include <lua.hpp>

#include <memory>

#include "haylen/3d/particles/ParticleSystem3D.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua {

template <> struct Type<haylen::particles3d::ParticleSystem3D> {
    static constexpr const char* kName = "haylen.ParticleSystem3D";
    using Storage = std::shared_ptr<haylen::particles3d::ParticleSystem3D>;
};

} // namespace haylen::lua

namespace haylen::lua::particles3d {

// Installs the `ParticleSystem3D` class of `haylen.particles3d`, the emitters of an effect that play together.
class ParticleSystem3DBinding final {
  public:
    static void install(lua_State* L);

  private:
    // Returns the emitter of the name with `system:emitter(name)`, or `nil`.
    static int emitter(lua_State* L);
    static int emitters(lua_State* L);
};

} // namespace haylen::lua::particles3d
