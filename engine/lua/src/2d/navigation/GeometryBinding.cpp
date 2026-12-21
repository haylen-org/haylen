#include "2d/navigation/GeometryBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <memory>
#include <vector>

#include "2d/navigation/NavigationOptions.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Circle2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::lua::navigation2d {

haylen::navigation2d::SourceGeometry2D& GeometryBinding::check(lua_State* L) {
    return lua::Userdata::check<haylen::navigation2d::SourceGeometry2D>(L, 1);
}

std::string GeometryBinding::readArea(lua_State* L, int index) {
    std::string area(haylen::navigation2d::SourceGeometry2D::kGround);
    if (!lua_isnoneornil(L, index)) {
        luaL_checktype(L, index, LUA_TTABLE);
        const lua::Options fields(L, index, {kAreaField});
        fields.read("area", area);
    }

    return area;
}

int GeometryBinding::create(lua_State* L) {
    lua::Userdata::emplace<haylen::navigation2d::SourceGeometry2D>(L, std::make_shared<haylen::navigation2d::SourceGeometry2D>());
    return 1;
}

// Adds an outline with `addPolygon(points[, {area}])`.
int GeometryBinding::addPolygon(lua_State* L) {
    haylen::navigation2d::SourceGeometry2D& self = check(L);
    const auto points = lua::Stack::read<std::vector<haylen::math::Vec2>>(L, 2);
    self.addPolygon(points, readArea(L, 3));
    return 0;
}

// Adds a box with `addBox(center, halfExtents[, {rotation, area}])`.
int GeometryBinding::addBox(lua_State* L) {
    haylen::navigation2d::SourceGeometry2D& self = check(L);
    const auto center = lua::Stack::read<haylen::math::Vec2>(L, 2);
    const auto halfExtents = lua::Stack::read<haylen::math::Vec2>(L, 3);
    float rotation = 0.0F;
    std::string area(haylen::navigation2d::SourceGeometry2D::kGround);
    if (!lua_isnoneornil(L, 4)) {
        luaL_checktype(L, 4, LUA_TTABLE);
        const lua::Options fields(L, 4, {kBoxFields});
        fields.read("rotation", rotation);
        fields.read("area", area);
    }

    self.addBox(center, halfExtents, rotation, area);
    return 0;
}

int GeometryBinding::addCircle(lua_State* L) {
    check(L).addCircle(lua::Stack::read<haylen::math::Circle2D>(L, 2), readArea(L, 3));
    return 0;
}

int GeometryBinding::addLink(lua_State* L) {
    check(L).addLink(NavigationOptions::readLink(L, 2, 3, 4));
    return 0;
}

int GeometryBinding::areas(lua_State* L) {
    lua::Stack::push(L, check(L).getAreas());
    return 1;
}

int GeometryBinding::bounds(lua_State* L) {
    const haylen::navigation2d::SourceGeometry2D& self = check(L);
    if (self.isEmpty()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, self.getBounds());
    return 1;
}

int GeometryBinding::polygonCount(lua_State* L) {
    lua::Stack::push(L, check(L).getPolygons().size());
    return 1;
}

// Lists the polygons as `{points, area}`.
int GeometryBinding::polygons(lua_State* L) {
    const haylen::navigation2d::SourceGeometry2D& self = check(L);
    const std::vector<haylen::navigation2d::SourceGeometry2D::Polygon>& all = self.getPolygons();
    lua_createtable(L, static_cast<int>(all.size()), 0);
    for (std::size_t index = 0; index < all.size(); ++index) {
        lua_createtable(L, 0, 2);
        lua::Stack::push(L, all[index].points);
        lua_setfield(L, -2, "points");
        NavigationOptions::pushAreaName(L, self.getAreas(), all[index].area);
        lua_setfield(L, -2, "area");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int GeometryBinding::links(lua_State* L) {
    const std::vector<haylen::navigation2d::NavLink2D>& all = check(L).getLinks();
    lua_createtable(L, static_cast<int>(all.size()), 0);
    for (std::size_t index = 0; index < all.size(); ++index) {
        NavigationOptions::pushLink(L, all[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

void GeometryBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::navigation2d::SourceGeometry2D>(L).function("addPolygon", &lua::Binding::native<&addPolygon>).function("addBox", &lua::Binding::native<&addBox>).function("addCircle", &lua::Binding::native<&addCircle>).function("addLink", &lua::Binding::native<&addLink>).property("areas", &lua::Binding::native<&areas>).property("bounds", &lua::Binding::native<&bounds>).property("polygonCount", &lua::Binding::native<&polygonCount>).function("polygons", &lua::Binding::native<&polygons>).function("links", &lua::Binding::native<&links>).install();
}

} // namespace haylen::lua::navigation2d
