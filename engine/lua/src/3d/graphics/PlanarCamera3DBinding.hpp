#pragma once

#include <array>
#include <optional>
#include <string_view>

#include "haylen/3d/graphics/Camera3D.hpp"

struct lua_State;

namespace haylen::lua::graphics3d {

// The functions of `haylen.graphics3d` that make the cameras of mirrors, refractors and portals, whose surfaces are tables of the corners `lowerLeft`, `lowerRight` and `upperLeft`, and which return a new camera, or nil when the camera does not stand in front of the surface.
class PlanarCamera3DBinding final {
  public:
    // Returns the camera of what a mirror shows with `reflect(camera, mirror)`.
    static int reflect(lua_State* L);

    // Returns the camera of what lies behind a refracting surface with `refract(camera, surface, indexOfRefraction)`.
    static int refract(lua_State* L);

    // Returns the camera of what the exit of a portal faces with `throughPortal(camera, entrance, exit)`.
    static int throughPortal(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 3> kSurfaceFields{"lowerLeft", "lowerRight", "upperLeft"};

    [[nodiscard]] static haylen::graphics3d::Camera3D::Screen readSurface(lua_State* L, int index);
    static int pushCamera(lua_State* L, const std::optional<haylen::graphics3d::Camera3D>& camera);
};

} // namespace haylen::lua::graphics3d
