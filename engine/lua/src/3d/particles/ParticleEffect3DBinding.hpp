#pragma once

#include <lua.hpp>

#include <memory>

#include "haylen/3d/particles/ParticleEffect3D.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua {

template <> struct Type<haylen::particles3d::ParticleEffect3D> {
    static constexpr const char* kName = "haylen.ParticleEffect3D";
    using Storage = std::shared_ptr<haylen::particles3d::ParticleEffect3D>;
};

} // namespace haylen::lua

namespace haylen::lua::particles3d {

// Installs the `ParticleEffect3D` class of `haylen.particles3d`, an effect that the asset type `particles3d` loads.
class ParticleEffect3DBinding final {
  public:
    static void install(lua_State* L);

  private:
    static int getTexturePath(lua_State* L);
    static int getConfig(lua_State* L);

    // Lists the emitters of a composite effect as `{name, offset, scale, texturePath, config}`.
    static int getParts(lua_State* L);

    // Pushes the path of a texture, or `nil` for an emitter without one.
    static void pushTexturePath(lua_State* L, const haylen::particles3d::ParticleEffect3D::Files& files);
};

} // namespace haylen::lua::particles3d
