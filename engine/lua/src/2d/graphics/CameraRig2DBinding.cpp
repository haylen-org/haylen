#include "2d/graphics/CameraRig2DBinding.hpp"

#include <lua.hpp>

#include <stdexcept>
#include <utility>
#include <vector>

#include "2d/graphics/CameraBinding.hpp"
#include "2d/graphics/StrokeBinding.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::graphics2d {

// The slack of the view comes from the dead zone and the drag margins, which take no negative values, so the view always has a range to rest in.
void CameraRig2DBinding::checkDeadZone(haylen::math::Vec2 value) {
    if (!(value.x >= 0.0F && value.y >= 0.0F)) {
        throw std::invalid_argument("The dead zone of a camera rig cannot be negative.");
    }
}

void CameraRig2DBinding::checkDragMargins(const haylen::math::Insets& value) {
    if (!(value.left >= 0.0F && value.top >= 0.0F && value.right >= 0.0F && value.bottom >= 0.0F)) {
        throw std::invalid_argument("The drag margins of a camera rig cannot be negative.");
    }
}

haylen::graphics2d::CameraRig2D& CameraRig2DBinding::check(lua_State* L) {
    return lua::Userdata::check<haylen::graphics2d::CameraRig2D>(L, 1);
}

// A zoom is one number for both axes or a vector.
haylen::math::Vec2 CameraRig2DBinding::readZoom(lua_State* L, int index) {
    if (lua_type(L, index) == LUA_TNUMBER) {
        const auto zoom = lua::Stack::read<float>(L, index);
        return {zoom, zoom};
    }

    return lua::Stack::read<haylen::math::Vec2>(L, index);
}

haylen::graphics2d::CameraRig2D::Zone CameraRig2DBinding::readZone(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    lua::Table::checkFields(L, index, {kZoneFields});
    haylen::graphics2d::CameraRig2D::Zone zone;
    lua::Table::readField(L, index, "name", zone.name);
    lua::Table::readField(L, index, "area", zone.area);
    lua::Table::readField(L, index, "limits", zone.limits);
    lua::Table::readField(L, index, "offset", zone.offset);
    lua::Table::readField(L, index, "priority", zone.priority);
    if (lua_getfield(L, index, "zoom") != LUA_TNIL) {
        zone.zoom = readZoom(L, lua_gettop(L));
    }

    lua_pop(L, 1);
    return zone;
}

void CameraRig2DBinding::readFollowing(lua_State* L, int index, haylen::graphics2d::CameraRig2D& rig) {
    lua::Table::readField(L, index, "positionSmoothing", rig.positionSmoothing);
    lua::Table::readField(L, index, "positionSmoothingSpeed", rig.positionSmoothingSpeed);
    lua::Table::readField(L, index, "limitSmoothing", rig.limitSmoothing);
    lua::Table::readField(L, index, "deadZone", rig.deadZone);
    lua::Table::readField(L, index, "dragHorizontal", rig.dragHorizontal);
    lua::Table::readField(L, index, "dragVertical", rig.dragVertical);
    lua::Table::readField(L, index, "dragMargins", rig.dragMargins);
    lua::Table::readField(L, index, "dragOffset", rig.dragOffset);
    lua::Table::readField(L, index, "lookAheadTime", rig.lookAheadTime);
    lua::Table::readField(L, index, "maxLookAhead", rig.maxLookAhead);
    lua::Table::readField(L, index, "lookAheadSmoothingSpeed", rig.lookAheadSmoothingSpeed);
    checkDeadZone(rig.deadZone);
    checkDragMargins(rig.dragMargins);
}

void CameraRig2DBinding::readZones(lua_State* L, int index, haylen::graphics2d::CameraRig2D& rig) {
    haylen::graphics2d::CameraRig2D::ZoneDefaults defaults;
    lua::Table::readField(L, index, "limits", defaults.limits);
    lua::Table::readField(L, index, "blendTime", defaults.blendTime);
    if (lua_getfield(L, index, "zoom") != LUA_TNIL) {
        defaults.zoom = readZoom(L, lua_gettop(L));
    }

    lua_pop(L, 1);
    rig.setZoneDefaults(defaults);

    if (lua_getfield(L, index, "zones") != LUA_TNIL) {
        lua::Table::requireType(L, "zones", LUA_TTABLE);
        const int list = lua_gettop(L);
        for (lua_Integer place = 1; place <= luaL_len(L, list); ++place) {
            lua_rawgeti(L, list, place);
            rig.addZone(readZone(L, lua_gettop(L)));
            lua_pop(L, 1);
        }
    }

    lua_pop(L, 1);
}

void CameraRig2DBinding::readRail(lua_State* L, int index, haylen::graphics2d::CameraRig2D& rig) {
    std::vector<haylen::math::Vec2> points;
    StrokeBinding::readPoints(L, index, points);
    rig.setRail(std::move(points));
}

// The options of every rig set how it follows, and the zones and the rail come with the kinds that have them.
int CameraRig2DBinding::create(lua_State* L) {
    const auto kind = lua::Stack::read<haylen::graphics2d::CameraRig2D::Kind>(L, 1);
    haylen::graphics2d::Camera& camera = lua::Userdata::check<haylen::graphics2d::Camera>(L, 2);
    const bool hasOptions = !lua_isnoneornil(L, 3);
    if (hasOptions) {
        luaL_checktype(L, 3, LUA_TTABLE);
        switch (kind) {
        case haylen::graphics2d::CameraRig2D::Kind::Follow:
            lua::Table::checkFields(L, 3, {kFollowFields});
            break;
        case haylen::graphics2d::CameraRig2D::Kind::Zones:
            lua::Table::checkFields(L, 3, {kFollowFields, kZonesFields});
            break;
        case haylen::graphics2d::CameraRig2D::Kind::Rail:
            lua::Table::checkFields(L, 3, {kFollowFields, kRailFields});
            break;
        }
    }

    haylen::graphics2d::CameraRig2D& rig = lua::Userdata::emplace<haylen::graphics2d::CameraRig2D>(L, kind, camera);
    const int created = lua_gettop(L);
    lua::Userdata::setField(L, created, "camera", 2);
    if (!hasOptions) {
        return 1;
    }

    readFollowing(L, 3, rig);
    if (kind == haylen::graphics2d::CameraRig2D::Kind::Zones) {
        readZones(L, 3, rig);
    }

    if (kind == haylen::graphics2d::CameraRig2D::Kind::Rail && lua_getfield(L, 3, "rail") != LUA_TNIL) {
        readRail(L, lua_gettop(L), rig);
    }

    // The rail, read or absent, stays above the rig until here.
    lua_settop(L, created);
    return 1;
}

// Moves the camera with `update(x, y, dt)`.
int CameraRig2DBinding::update(lua_State* L) {
    check(L).update(CameraBinding::readPoint(L, 2), CameraBinding::readSeconds(L, 4), CameraBinding::getScreen(L));
    return 0;
}

// Frames a list of points with `frame({{x, y}, ...}, padding, dt)`.
int CameraRig2DBinding::frame(lua_State* L) {
    haylen::graphics2d::CameraRig2D& rig = check(L);
    lua::Stack::readInto(L, 2, framedPoints);
    rig.frame(framedPoints, lua::Stack::read<float>(L, 3), CameraBinding::readSeconds(L, 4), CameraBinding::getScreen(L));
    return 0;
}

int CameraRig2DBinding::snapTo(lua_State* L) {
    check(L).snapTo(CameraBinding::readPoint(L, 2), CameraBinding::getScreen(L));
    return 0;
}

int CameraRig2DBinding::resetSmoothing(lua_State* L) {
    check(L).resetSmoothing(CameraBinding::getScreen(L));
    return 0;
}

int CameraRig2DBinding::align(lua_State* L) {
    check(L).align(CameraBinding::getScreen(L));
    return 0;
}

int CameraRig2DBinding::drawDebug(lua_State* L) {
    check(L).drawDebug(lua::Runtime::getEngine(L).getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer(), CameraBinding::getScreen(L), lua::TypeConverter2D::readDrawOrder(L, 2));
    return 0;
}

int CameraRig2DBinding::addZone(lua_State* L) {
    check(L).addZone(readZone(L, 2));
    return 0;
}

int CameraRig2DBinding::removeZone(lua_State* L) {
    check(L).removeZone(lua::Stack::read<std::string_view>(L, 2));
    return 0;
}

int CameraRig2DBinding::clearZones(lua_State* L) {
    check(L).clearZones();
    return 0;
}

int CameraRig2DBinding::setRail(lua_State* L) {
    readRail(L, 2, check(L));
    return 0;
}

int CameraRig2DBinding::project(lua_State* L) {
    return CameraBinding::pushPoint(L, check(L).project(CameraBinding::readPoint(L, 2)));
}

int CameraRig2DBinding::getCamera(lua_State* L) {
    lua::Userdata::pushField(L, 1, "camera");
    return 1;
}

int CameraRig2DBinding::getKind(lua_State* L) {
    lua::Stack::push(L, check(L).getKind());
    return 1;
}

int CameraRig2DBinding::zone(lua_State* L) {
    const haylen::graphics2d::CameraRig2D::Zone* current = check(L).getZone();
    if (current == nullptr) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, current->name);
    return 1;
}

int CameraRig2DBinding::zoneCount(lua_State* L) {
    lua::Stack::push(L, check(L).getZones().size());
    return 1;
}

int CameraRig2DBinding::getBlendTime(lua_State* L) {
    lua::Stack::push(L, check(L).getZoneDefaults().blendTime);
    return 1;
}

int CameraRig2DBinding::setBlendTime(lua_State* L) {
    haylen::graphics2d::CameraRig2D& rig = check(L);
    haylen::graphics2d::CameraRig2D::ZoneDefaults defaults = rig.getZoneDefaults();
    defaults.blendTime = lua::Stack::read<float>(L, 3);
    rig.setZoneDefaults(defaults);
    return 0;
}

void CameraRig2DBinding::install(lua_State* L) {
    using Rig = haylen::graphics2d::CameraRig2D;
    lua::ClassBuilder<Rig>(L).property("kind", &getKind).property("camera", &getCamera).field<&Rig::positionSmoothing>("positionSmoothing").field<&Rig::positionSmoothingSpeed>("positionSmoothingSpeed").field<&Rig::limitSmoothing>("limitSmoothing").checkedField<&Rig::deadZone, &checkDeadZone>("deadZone").field<&Rig::dragHorizontal>("dragHorizontal").field<&Rig::dragVertical>("dragVertical").checkedField<&Rig::dragMargins, &checkDragMargins>("dragMargins").field<&Rig::dragOffset>("dragOffset").field<&Rig::lookAheadTime>("lookAheadTime").field<&Rig::maxLookAhead>("maxLookAhead").field<&Rig::lookAheadSmoothingSpeed>("lookAheadSmoothingSpeed").property("zone", &zone).property("zoneCount", &zoneCount).property("blendTime", &getBlendTime, &lua::Binding::native<&setBlendTime>).function("update", &lua::Binding::native<&update>).function("frame", &lua::Binding::native<&frame>).function("snapTo", &lua::Binding::native<&snapTo>).function("resetSmoothing", &lua::Binding::native<&resetSmoothing>).function("align", &lua::Binding::native<&align>).function("drawDebug", &lua::Binding::native<&drawDebug>).function("addZone", &lua::Binding::native<&addZone>).function("removeZone", &lua::Binding::native<&removeZone>).function("clearZones", &lua::Binding::native<&clearZones>).function("setRail", &lua::Binding::native<&setRail>).function("project", &lua::Binding::native<&project>).install();
}

} // namespace haylen::lua::graphics2d
