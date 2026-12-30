#pragma once

#include <array>
#include <string_view>

#include "haylen/lua/Options.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

struct lua_State;

namespace haylen::graphics2d {
class Camera2D;
}

namespace haylen::lua::graphics2d {

// Installs the `Camera2D` class of `haylen.graphics2d`. Its methods measure the view with the visible design area as the screen, as world canvases do, and take screen points in design coordinates.
class Camera2DBinding final {
  public:
    static void install(lua_State* L);

    [[nodiscard]] static haylen::math::Rect2D getScreen(lua_State* L);

    // Reads the seconds a camera moves forward by, which are finite and not negative.
    [[nodiscard]] static float readSeconds(lua_State* L, int index);

    [[nodiscard]] static haylen::math::Vec2 readPoint(lua_State* L, int index);
    static int pushPoint(lua_State* L, haylen::math::Vec2 point);

    // Makes a camera with `newCamera({position = {x, y}, zoom = {2, 2}, limits = rect, ...})`, whose options are the properties of the camera that a script writes.
    static int create(lua_State* L);

  private:
    // The options that `newCamera` takes besides the limits of the zoom, which it takes first, so the zoom stays between them.
    static constexpr std::array<std::string_view, 2> kZoomLimits{"minZoom", "maxZoom"};
    static constexpr std::array<std::string_view, 17> kFields{"position", "x", "y", "offset", "anchor", "zoom", "rotation", "rotationMode", "viewport", "limits", "rotationSmoothingSpeed", "maxShakeOffset", "maxShakeAngle", "shakeFrequency", "traumaDecay", "trauma", "pixelSnap"};

    // Sets the limits of the zoom that the options name, in the order that keeps the smallest one below the largest one on the way.
    static void readZoomLimits(const lua::Options& fields, haylen::graphics2d::Camera2D& camera);

    static int update(lua_State* L);
    static int clampToLimits(lua_State* L);
    static int resetSmoothing(lua_State* L);
    static int snapTo(lua_State* L);
    static int zoomAt(lua_State* L);
    static int shake(lua_State* L);
    static int flash(lua_State* L);
    static int visibleBounds(lua_State* L);
    static int viewTransform(lua_State* L);
    static int viewSize(lua_State* L);
    static int worldToScreen(lua_State* L);
    static int screenToWorld(lua_State* L);
    static int screenRay(lua_State* L);
    static int debugDraw(lua_State* L);
    static int getX(lua_State* L);
    static int setX(lua_State* L);
    static int getY(lua_State* L);
    static int setY(lua_State* L);
};

} // namespace haylen::lua::graphics2d
