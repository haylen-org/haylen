#pragma once

struct lua_State;

namespace haylen::lua::graphics3d {

// Adds the functions of `haylen.graphics3d` that reach the cameras of the `camera3d` components of 3D nodes: `camera`, which reads the camera of a component at its node, and `setCamera`, which gives a component the camera it draws with.
class CameraComponent3DBinding final {
  public:
    static int getCamera(lua_State* L);
    static int setCamera(lua_State* L);
};

} // namespace haylen::lua::graphics3d
