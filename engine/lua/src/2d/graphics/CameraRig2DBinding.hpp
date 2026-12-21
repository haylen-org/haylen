#pragma once

#include <array>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/CameraRig2D.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Vec2.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics2d::CameraRig2D> {
    static constexpr const char* kName = "haylen.CameraRig2D";
    using Storage = haylen::graphics2d::CameraRig2D;
};

} // namespace haylen::lua

namespace haylen::lua::graphics2d {

// Installs the `CameraRig2D` class of `haylen.graphics2d`. Its methods measure the view with the visible design area as the screen, like the methods of a camera, and the rig keeps its camera alive.
class CameraRig2DBinding final {
  public:
    static void install(lua_State* L);

    // Creates a rig with `graphics2d.newCameraRig(kind, camera[, options])`.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 11> kFollowFields{"positionSmoothing", "positionSmoothingSpeed", "limitSmoothing", "deadZone", "dragHorizontal", "dragVertical", "dragMargins", "dragOffset", "lookAheadTime", "maxLookAhead", "lookAheadSmoothingSpeed"};
    static constexpr std::array<std::string_view, 4> kZonesFields{"limits", "zoom", "blendTime", "zones"};
    static constexpr std::array<std::string_view, 1> kRailFields{"rail"};
    static constexpr std::array<std::string_view, 6> kZoneFields{"name", "area", "limits", "zoom", "offset", "priority"};

    // Kept from call to call on the frame thread, so points framed every frame allocate nothing once they have grown.
    inline static std::vector<haylen::math::Vec2> framedPoints;

    static void checkDeadZone(haylen::math::Vec2 value);
    static void checkDragMargins(const haylen::math::Insets& value);
    [[nodiscard]] static haylen::graphics2d::CameraRig2D& check(lua_State* L);
    [[nodiscard]] static haylen::math::Vec2 readZoom(lua_State* L, int index);
    [[nodiscard]] static haylen::graphics2d::CameraRig2D::Zone readZone(lua_State* L, int index);
    static void readOptions(lua_State* L, int index, haylen::graphics2d::CameraRig2D& rig);
    static void readFollowing(const lua::Options& fields, haylen::graphics2d::CameraRig2D& rig);
    static void readZones(lua_State* L, int index, const lua::Options& fields, haylen::graphics2d::CameraRig2D& rig);
    [[nodiscard]] static std::span<const std::string_view> getKindFields(haylen::graphics2d::CameraRig2D::Kind kind);
    static void readRail(lua_State* L, int index, haylen::graphics2d::CameraRig2D& rig);
    static void pushZone(lua_State* L, const haylen::graphics2d::CameraRig2D::Zone& zone);
    static void pushZones(lua_State* L, const haylen::graphics2d::CameraRig2D& rig);
    static void pushRail(lua_State* L, const haylen::graphics2d::CameraRig2D& rig);
    static int configure(lua_State* L);
    static int options(lua_State* L);
    static int zones(lua_State* L);
    static int update(lua_State* L);
    static int frame(lua_State* L);
    static int snapTo(lua_State* L);
    static int resetSmoothing(lua_State* L);
    static int align(lua_State* L);
    static int drawDebug(lua_State* L);
    static int addZone(lua_State* L);
    static int removeZone(lua_State* L);
    static int clearZones(lua_State* L);
    static int setRail(lua_State* L);
    static int project(lua_State* L);
    static int getCamera(lua_State* L);
    static int getKind(lua_State* L);
    static int zone(lua_State* L);
    static int zoneCount(lua_State* L);
    static int getBlendTime(lua_State* L);
    static int setBlendTime(lua_State* L);
};

} // namespace haylen::lua::graphics2d
