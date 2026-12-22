#pragma once

struct lua_State;

namespace haylen::lua::graphics3d {

// Adds the functions of `haylen.graphics3d` that give the `environment3d` components of 3D nodes their environment: `setEnvironment`, which gives a component an environment or none, and `environment`, which reads it.
class EnvironmentComponent3DBinding final {
  public:
    static int setEnvironment(lua_State* L);
    static int getEnvironment(lua_State* L);
};

} // namespace haylen::lua::graphics3d
