#include "2d/lighting/Occluder2DBinding.hpp"

#include <stdexcept>
#include <utility>

#include "2d/tiled/Tiled2DBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/ValueCheck.hpp"

namespace haylen::lua::lighting2d {

void Occluder2DBinding::readPoints(lua_State* L, int index, std::vector<haylen::math::Vec2>& points) {
    lua::ValueCheck::requireType(L, index, LUA_TTABLE);
    const int table = lua_absindex(L, index);
    lua_rawgeti(L, table, 1);
    const bool flat = lua_type(L, -1) == LUA_TNUMBER;
    lua_pop(L, 1);

    if (!flat) {
        lua::Stack::readInto(L, table, points);
        return;
    }

    // The list may sit in a field of a table, so the error names the list instead of an argument.
    const auto count = static_cast<std::size_t>(lua_rawlen(L, table));
    points.resize(count / 2);
    bool numbers = count % 2 == 0;
    for (std::size_t point = 0; numbers && point < points.size(); ++point) {
        lua_rawgeti(L, table, static_cast<lua_Integer>(point * 2 + 1));
        lua_rawgeti(L, table, static_cast<lua_Integer>(point * 2 + 2));
        numbers = lua_type(L, -2) == LUA_TNUMBER && lua_type(L, -1) == LUA_TNUMBER;
        points[point] = {lua::Converter<float>::fromNumber(lua_tonumber(L, -2)), lua::Converter<float>::fromNumber(lua_tonumber(L, -1))};
        lua_pop(L, 2);
    }

    if (!numbers) {
        throw std::invalid_argument("A flat list of points needs two numbers per point.");
    }
}

void Occluder2DBinding::read(lua_State* L, int index, haylen::lighting2d::Occluder2D& occluder) {
    if (const haylen::lighting2d::Occluder2D* found = lua::Userdata::test<haylen::lighting2d::Occluder2D>(L, index)) {
        occluder = *found;
        return;
    }

    // The table starts from the defaults, while the points keep the storage they had.
    occluder = haylen::lighting2d::Occluder2D{.points = std::move(occluder.points)};
    occluder.points.clear();

    if (lua_isnoneornil(L, index)) {
        return;
    }

    lua::ValueCheck::requireType(L, index, LUA_TTABLE);
    const int table = lua_absindex(L, index);
    const lua::Options fields(L, table, {kFields});
    lua_getfield(L, table, "points");
    if (!lua_isnil(L, -1)) {
        readPoints(L, -1, occluder.points);
    }

    lua_pop(L, 1);
    fields.read("closed", occluder.closed);
    fields.read("cull", occluder.cull);
    fields.read("mask", occluder.mask);
    fields.read("position", occluder.position);
    fields.read("x", occluder.position.x);
    fields.read("y", occluder.position.y);
    fields.read("rotation", occluder.rotation);
    fields.read("scaleX", occluder.scale.x);
    fields.read("scaleY", occluder.scale.y);
}

std::vector<haylen::lighting2d::Occluder2D> Occluder2DBinding::readList(lua_State* L, int index) {
    lua::ValueCheck::requireType(L, index, LUA_TTABLE);
    const int table = lua_absindex(L, index);
    std::vector<haylen::lighting2d::Occluder2D> occluders(static_cast<std::size_t>(lua_rawlen(L, table)));
    for (std::size_t place = 0; place < occluders.size(); ++place) {
        lua_rawgeti(L, table, static_cast<lua_Integer>(place + 1));
        read(L, -1, occluders[place]);
        lua_pop(L, 1);
    }

    return occluders;
}

void Occluder2DBinding::pushList(lua_State* L, std::vector<haylen::lighting2d::Occluder2D> occluders) {
    lua_createtable(L, static_cast<int>(occluders.size()), 0);
    for (std::size_t index = 0; index < occluders.size(); ++index) {
        lua::Userdata::emplace<haylen::lighting2d::Occluder2D>(L, std::move(occluders[index]));
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

int Occluder2DBinding::newOccluder(lua_State* L) {
    haylen::lighting2d::Occluder2D occluder;
    read(L, 1, occluder);
    lua::Userdata::emplace<haylen::lighting2d::Occluder2D>(L, std::move(occluder));
    return 1;
}

int Occluder2DBinding::fromMap(lua_State* L) {
    const haylen::tiled::Map2D& map = lua::Userdata::check<haylen::tiled::Map2D>(L, 1);
    pushList(L, haylen::lighting2d::Occluder2D::fromMap(map, lua_isnoneornil(L, 2) ? std::string_view{} : lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

int Occluder2DBinding::getPoints(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::lighting2d::Occluder2D>(L, 1).points);
    return 1;
}

int Occluder2DBinding::setPoints(lua_State* L) {
    haylen::lighting2d::Occluder2D& occluder = lua::Userdata::check<haylen::lighting2d::Occluder2D>(L, 1);

    // A list that is refused leaves the points as they were.
    std::vector<haylen::math::Vec2> points;
    readPoints(L, 3, points);
    occluder.points = std::move(points);
    return 0;
}

int Occluder2DBinding::worldPoints(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::lighting2d::Occluder2D>(L, 1).getWorldPoints());
    return 1;
}

void Occluder2DBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::lighting2d::Occluder2D>(L).property("points", &lua::Binding::native<&getPoints>, &lua::Binding::native<&setPoints>).field<&haylen::lighting2d::Occluder2D::closed>("closed").field<&haylen::lighting2d::Occluder2D::cull>("cull").field<&haylen::lighting2d::Occluder2D::mask>("mask").nestedField<&haylen::lighting2d::Occluder2D::position, &haylen::math::Vec2::x>("x").nestedField<&haylen::lighting2d::Occluder2D::position, &haylen::math::Vec2::y>("y").field<&haylen::lighting2d::Occluder2D::position>("position").field<&haylen::lighting2d::Occluder2D::rotation>("rotation").nestedField<&haylen::lighting2d::Occluder2D::scale, &haylen::math::Vec2::x>("scaleX").nestedField<&haylen::lighting2d::Occluder2D::scale, &haylen::math::Vec2::y>("scaleY").function("worldPoints", &lua::Binding::native<&worldPoints>).install();
}

} // namespace haylen::lua::lighting2d
