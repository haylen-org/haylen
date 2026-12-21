#include "2d/graphics/CameraRig2DBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <span>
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

// The dead zone and the drag margins are checked before they reach the rig, so options that fail leave its slack as it was.
void CameraRig2DBinding::readFollowing(lua_State* L, int index, haylen::graphics2d::CameraRig2D& rig) {
    haylen::math::Vec2 deadZone = rig.deadZone;
    haylen::math::Insets dragMargins = rig.dragMargins;
    lua::Table::readField(L, index, "deadZone", deadZone);
    lua::Table::readField(L, index, "dragMargins", dragMargins);
    checkDeadZone(deadZone);
    checkDragMargins(dragMargins);

    rig.deadZone = deadZone;
    rig.dragMargins = dragMargins;
    lua::Table::readField(L, index, "positionSmoothing", rig.positionSmoothing);
    lua::Table::readField(L, index, "positionSmoothingSpeed", rig.positionSmoothingSpeed);
    lua::Table::readField(L, index, "limitSmoothing", rig.limitSmoothing);
    lua::Table::readField(L, index, "dragHorizontal", rig.dragHorizontal);
    lua::Table::readField(L, index, "dragVertical", rig.dragVertical);
    lua::Table::readField(L, index, "dragOffset", rig.dragOffset);
    lua::Table::readField(L, index, "lookAheadTime", rig.lookAheadTime);
    lua::Table::readField(L, index, "maxLookAhead", rig.maxLookAhead);
    lua::Table::readField(L, index, "lookAheadSmoothingSpeed", rig.lookAheadSmoothingSpeed);
}

// The zones of the options take the place of every zone the rig has.
void CameraRig2DBinding::readZones(lua_State* L, int index, haylen::graphics2d::CameraRig2D& rig) {
    haylen::graphics2d::CameraRig2D::ZoneDefaults defaults = rig.getZoneDefaults();
    lua::Table::readField(L, index, "limits", defaults.limits);
    lua::Table::readField(L, index, "blendTime", defaults.blendTime);
    if (lua_getfield(L, index, "zoom") != LUA_TNIL) {
        defaults.zoom = readZoom(L, lua_gettop(L));
    }

    lua_pop(L, 1);
    rig.setZoneDefaults(defaults);

    if (lua_getfield(L, index, "zones") != LUA_TNIL) {
        lua::Table::requireType(L, "zones", LUA_TTABLE);
        rig.clearZones();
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
void CameraRig2DBinding::readOptions(lua_State* L, int index, haylen::graphics2d::CameraRig2D& rig) {
    luaL_checktype(L, index, LUA_TTABLE);
    switch (rig.getKind()) {
    case haylen::graphics2d::CameraRig2D::Kind::Follow:
        lua::Table::checkFields(L, index, {kFollowFields});
        break;
    case haylen::graphics2d::CameraRig2D::Kind::Zones:
        lua::Table::checkFields(L, index, {kFollowFields, kZonesFields});
        break;
    case haylen::graphics2d::CameraRig2D::Kind::Rail:
        lua::Table::checkFields(L, index, {kFollowFields, kRailFields});
        break;
    }

    readFollowing(L, index, rig);
    if (rig.getKind() == haylen::graphics2d::CameraRig2D::Kind::Zones) {
        readZones(L, index, rig);
    }

    if (rig.getKind() == haylen::graphics2d::CameraRig2D::Kind::Rail && lua_getfield(L, index, "rail") != LUA_TNIL) {
        readRail(L, lua_gettop(L), rig);
    }
}

int CameraRig2DBinding::create(lua_State* L) {
    const auto kind = lua::Stack::read<haylen::graphics2d::CameraRig2D::Kind>(L, 1);
    haylen::graphics2d::Camera& camera = lua::Userdata::check<haylen::graphics2d::Camera>(L, 2);
    const bool hasOptions = !lua_isnoneornil(L, 3);
    if (hasOptions) {
        luaL_checktype(L, 3, LUA_TTABLE);
    }

    haylen::graphics2d::CameraRig2D& rig = lua::Userdata::emplace<haylen::graphics2d::CameraRig2D>(L, kind, camera);
    const int created = lua_gettop(L);
    lua::Userdata::setField(L, created, "camera", 2);
    if (hasOptions) {
        readOptions(L, 3, rig);
    }

    // The rail, read or absent, stays above the rig until here.
    lua_settop(L, created);
    return 1;
}

// Changes the options that the table names with `setOptions(options)`, which takes what `graphics2d.newCameraRig` takes for the kind of the rig.
int CameraRig2DBinding::setOptions(lua_State* L) {
    readOptions(L, 2, check(L));
    return 0;
}

// The property `options` holds every option of the rig, in the form `graphics2d.newCameraRig` and `setOptions` take.
int CameraRig2DBinding::options(lua_State* L) {
    const haylen::graphics2d::CameraRig2D& rig = check(L);
    lua_createtable(L, 0, static_cast<int>(kFollowFields.size() + kZonesFields.size()));
    lua::Stack::push(L, rig.positionSmoothing);
    lua_setfield(L, -2, "positionSmoothing");
    lua::Stack::push(L, rig.positionSmoothingSpeed);
    lua_setfield(L, -2, "positionSmoothingSpeed");
    lua::Stack::push(L, rig.limitSmoothing);
    lua_setfield(L, -2, "limitSmoothing");
    lua::Stack::push(L, rig.deadZone);
    lua_setfield(L, -2, "deadZone");
    lua::Stack::push(L, rig.dragHorizontal);
    lua_setfield(L, -2, "dragHorizontal");
    lua::Stack::push(L, rig.dragVertical);
    lua_setfield(L, -2, "dragVertical");
    lua::Stack::push(L, rig.dragMargins);
    lua_setfield(L, -2, "dragMargins");
    lua::Stack::push(L, rig.dragOffset);
    lua_setfield(L, -2, "dragOffset");
    lua::Stack::push(L, rig.lookAheadTime);
    lua_setfield(L, -2, "lookAheadTime");
    lua::Stack::push(L, rig.maxLookAhead);
    lua_setfield(L, -2, "maxLookAhead");
    lua::Stack::push(L, rig.lookAheadSmoothingSpeed);
    lua_setfield(L, -2, "lookAheadSmoothingSpeed");

    if (rig.getKind() == haylen::graphics2d::CameraRig2D::Kind::Zones) {
        const haylen::graphics2d::CameraRig2D::ZoneDefaults& defaults = rig.getZoneDefaults();
        lua::Stack::push(L, defaults.limits);
        lua_setfield(L, -2, "limits");
        lua::Stack::push(L, defaults.zoom);
        lua_setfield(L, -2, "zoom");
        lua::Stack::push(L, defaults.blendTime);
        lua_setfield(L, -2, "blendTime");
        pushZones(L, rig);
        lua_setfield(L, -2, "zones");
    }

    if (rig.getKind() == haylen::graphics2d::CameraRig2D::Kind::Rail && !rig.getRail().empty()) {
        pushRail(L, rig);
        lua_setfield(L, -2, "rail");
    }

    return 1;
}

int CameraRig2DBinding::zones(lua_State* L) {
    pushZones(L, check(L));
    return 1;
}

void CameraRig2DBinding::pushZone(lua_State* L, const haylen::graphics2d::CameraRig2D::Zone& zone) {
    lua_createtable(L, 0, static_cast<int>(kZoneFields.size()));
    lua::Stack::push(L, zone.name);
    lua_setfield(L, -2, "name");
    lua::Stack::push(L, zone.area);
    lua_setfield(L, -2, "area");
    lua::Stack::push(L, zone.limits);
    lua_setfield(L, -2, "limits");
    lua::Stack::push(L, zone.zoom);
    lua_setfield(L, -2, "zoom");
    lua::Stack::push(L, zone.offset);
    lua_setfield(L, -2, "offset");
    lua::Stack::push(L, zone.priority);
    lua_setfield(L, -2, "priority");
}

void CameraRig2DBinding::pushZones(lua_State* L, const haylen::graphics2d::CameraRig2D& rig) {
    const std::span<const haylen::graphics2d::CameraRig2D::Zone> list = rig.getZones();
    lua_createtable(L, static_cast<int>(list.size()), 0);
    for (std::size_t place = 0; place < list.size(); ++place) {
        pushZone(L, list[place]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(place + 1));
    }
}

// Pushes the rail as the flat list `{x1, y1, x2, y2, ...}` that `setRail` takes.
void CameraRig2DBinding::pushRail(lua_State* L, const haylen::graphics2d::CameraRig2D& rig) {
    const std::span<const haylen::math::Vec2> points = rig.getRail();
    lua_createtable(L, static_cast<int>(points.size() * 2), 0);
    lua_Integer place = 0;
    for (const haylen::math::Vec2 point : points) {
        lua::Stack::push(L, point.x);
        lua_rawseti(L, -2, ++place);
        lua::Stack::push(L, point.y);
        lua_rawseti(L, -2, ++place);
    }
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
    lua::ClassBuilder<Rig>(L).property("kind", &getKind).property("camera", &getCamera).field<&Rig::positionSmoothing>("positionSmoothing").field<&Rig::positionSmoothingSpeed>("positionSmoothingSpeed").field<&Rig::limitSmoothing>("limitSmoothing").checkedField<&Rig::deadZone, &checkDeadZone>("deadZone").field<&Rig::dragHorizontal>("dragHorizontal").field<&Rig::dragVertical>("dragVertical").checkedField<&Rig::dragMargins, &checkDragMargins>("dragMargins").field<&Rig::dragOffset>("dragOffset").field<&Rig::lookAheadTime>("lookAheadTime").field<&Rig::maxLookAhead>("maxLookAhead").field<&Rig::lookAheadSmoothingSpeed>("lookAheadSmoothingSpeed").property("zone", &zone).property("zoneCount", &zoneCount).property("zones", &lua::Binding::native<&zones>).property("options", &lua::Binding::native<&options>).property("blendTime", &getBlendTime, &lua::Binding::native<&setBlendTime>).function("setOptions", &lua::Binding::native<&setOptions>).function("update", &lua::Binding::native<&update>).function("frame", &lua::Binding::native<&frame>).function("snapTo", &lua::Binding::native<&snapTo>).function("resetSmoothing", &lua::Binding::native<&resetSmoothing>).function("align", &lua::Binding::native<&align>).function("drawDebug", &lua::Binding::native<&drawDebug>).function("addZone", &lua::Binding::native<&addZone>).function("removeZone", &lua::Binding::native<&removeZone>).function("clearZones", &lua::Binding::native<&clearZones>).function("setRail", &lua::Binding::native<&setRail>).function("project", &lua::Binding::native<&project>).install();
}

} // namespace haylen::lua::graphics2d
