#include "2d/animation/Chain2DBinding.hpp"

#include <lua.hpp>

#include <cstdint>
#include <format>
#include <stdexcept>
#include <vector>

#include "core/FloatBufferBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::animation2d {

// Takes the lengths of the segments as `lengths`, or as `segments` of the same `length`.
int Chain2DBinding::create(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kOptionFields});
    haylen::animation2d::Chain2D::Options options;
    fields.read("x", options.root.x);
    fields.read("y", options.root.y);
    fields.read("lengths", options.lengths);
    fields.read("angle", options.angle);
    fields.read("maxBend", options.maxBend);

    lua_Integer segments = 0;
    float length = 0.0F;
    fields.read("segments", segments);
    fields.read("length", length);
    const bool even = segments != 0 || length != 0.0F;
    if (even == !options.lengths.empty()) {
        throw std::runtime_error("A chain takes the lengths of its segments either as \"lengths\" or as \"segments\" of the same \"length\".");
    }

    if (even) {
        if (segments < 1 || static_cast<std::uint64_t>(segments) > haylen::animation2d::Chain2D::kMaxSegments) {
            throw std::runtime_error(std::format("A chain needs from 1 to {} segments in \"segments\".", haylen::animation2d::Chain2D::kMaxSegments));
        }

        options.lengths.assign(static_cast<std::size_t>(segments), length);
    }

    lua::Userdata::emplace<haylen::animation2d::Chain2D>(L, std::make_shared<haylen::animation2d::Chain2D>(options));
    return 1;
}

std::size_t Chain2DBinding::checkPoint(lua_State* L, int index, const haylen::animation2d::Chain2D& chain) {
    const lua_Integer number = luaL_checkinteger(L, index);
    luaL_argcheck(L, number >= 1 && static_cast<std::size_t>(number) <= chain.size(), index, "points are numbered from one to the count of the chain");
    return static_cast<std::size_t>(number - 1);
}

// Reads the options of a reach in one pass, since a leg reaches every frame.
int Chain2DBinding::reach(lua_State* L) {
    haylen::animation2d::Chain2D& chain = lua::Userdata::check<haylen::animation2d::Chain2D>(L, 1);
    const haylen::math::Vec2 target{lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3)};
    haylen::animation2d::Chain2D::Reach options;
    if (!lua_isnoneornil(L, 4)) {
        luaL_checktype(L, 4, LUA_TTABLE);
        // clang-format off
        lua::Table::readFields(L, 4, kReachFields, {}, [L, &options](std::string_view key) {
            if (key == "pole") {
                haylen::math::Vec2 pole;
                lua::Table::readValue(L, key, pole);
                options.pole = pole;
            } else if (key == "iterations") {
                lua::Table::readValue(L, key, options.iterations);
            } else {
                lua::Table::readValue(L, key, options.tolerance);
            }
        });
        // clang-format on
        luaL_argcheck(L, options.iterations >= 1 && options.iterations <= haylen::animation2d::Chain2D::kMaxIterations, 4, "a reach needs from 1 to 1000 iterations");
    }

    lua::Stack::push(L, chain.reach(target, options));
    return 1;
}

int Chain2DBinding::follow(lua_State* L) {
    lua::Userdata::check<haylen::animation2d::Chain2D>(L, 1).follow({lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3)});
    return 0;
}

int Chain2DBinding::straighten(lua_State* L) {
    lua::Userdata::check<haylen::animation2d::Chain2D>(L, 1).straighten(lua::Stack::read<float>(L, 2));
    return 0;
}

int Chain2DBinding::point(lua_State* L) {
    const haylen::animation2d::Chain2D& chain = lua::Userdata::check<haylen::animation2d::Chain2D>(L, 1);
    const haylen::math::Vec2 value = chain.getPoints()[checkPoint(L, 2, chain)];
    lua::Stack::push(L, value.x);
    lua::Stack::push(L, value.y);
    return 2;
}

int Chain2DBinding::setPoint(lua_State* L) {
    haylen::animation2d::Chain2D& chain = lua::Userdata::check<haylen::animation2d::Chain2D>(L, 1);
    chain.setPoint(checkPoint(L, 2, chain), {lua::Stack::read<float>(L, 3), lua::Stack::read<float>(L, 4)});
    return 0;
}

// Returns the angle of a segment, which runs from its point to the next one.
int Chain2DBinding::angle(lua_State* L) {
    const haylen::animation2d::Chain2D& chain = lua::Userdata::check<haylen::animation2d::Chain2D>(L, 1);
    const lua_Integer segment = luaL_checkinteger(L, 2);
    luaL_argcheck(L, segment >= 1 && static_cast<std::size_t>(segment) < chain.size(), 2, "segments are numbered from one to the count of the chain minus one");
    const std::span<const haylen::math::Vec2> points = chain.getPoints();
    lua::Stack::push(L, (points[static_cast<std::size_t>(segment)] - points[static_cast<std::size_t>(segment - 1)]).getAngle());
    return 1;
}

// Writes the x and y of every point into a float buffer from the value at `first` on.
int Chain2DBinding::writePoints(lua_State* L) {
    const haylen::animation2d::Chain2D& chain = lua::Userdata::check<haylen::animation2d::Chain2D>(L, 1);
    haylen::core::FloatBuffer& buffer = lua::Userdata::check<haylen::core::FloatBuffer>(L, 2);
    const lua_Integer first = luaL_optinteger(L, 3, 1);
    luaL_argcheck(L, first >= 1, 3, "the values of a buffer are numbered from one");
    const std::size_t start = static_cast<std::size_t>(first - 1);
    if (start + chain.size() * 2 > buffer.size()) {
        throw std::runtime_error(std::format("The buffer holds {} values, and the {} points of the chain need {} from value {} on.", buffer.size(), chain.size(), chain.size() * 2, first));
    }

    const std::span<float> values = buffer.getValues().subspan(start);
    for (std::size_t index = 0; index < chain.size(); ++index) {
        values[index * 2] = chain.getPoints()[index].x;
        values[index * 2 + 1] = chain.getPoints()[index].y;
    }

    return 0;
}

int Chain2DBinding::getX(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::animation2d::Chain2D>(L, 1).getRoot().x);
    return 1;
}

int Chain2DBinding::setX(lua_State* L) {
    haylen::animation2d::Chain2D& chain = lua::Userdata::check<haylen::animation2d::Chain2D>(L, 1);
    chain.setRoot({lua::Stack::read<float>(L, 3), chain.getRoot().y});
    return 0;
}

int Chain2DBinding::getY(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::animation2d::Chain2D>(L, 1).getRoot().y);
    return 1;
}

int Chain2DBinding::setY(lua_State* L) {
    haylen::animation2d::Chain2D& chain = lua::Userdata::check<haylen::animation2d::Chain2D>(L, 1);
    chain.setRoot({chain.getRoot().x, lua::Stack::read<float>(L, 3)});
    return 0;
}

int Chain2DBinding::getSize(lua_State* L) {
    lua::Stack::push(L, static_cast<lua_Integer>(lua::Userdata::check<haylen::animation2d::Chain2D>(L, 1).size()));
    return 1;
}

int Chain2DBinding::length(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::animation2d::Chain2D>(L, 1).getTotalLength());
    return 1;
}

void Chain2DBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::animation2d::Chain2D>(L).function("reach", &lua::Binding::native<&reach>).function("follow", &lua::Binding::native<&follow>).function("straighten", &lua::Binding::native<&straighten>).function("point", &lua::Binding::native<&point>).function("setPoint", &lua::Binding::native<&setPoint>).function("angle", &lua::Binding::native<&angle>).function("writePoints", &lua::Binding::native<&writePoints>).property("x", &lua::Binding::native<&getX>, &lua::Binding::native<&setX>).property("y", &lua::Binding::native<&getY>, &lua::Binding::native<&setY>).property("size", &lua::Binding::native<&getSize>).property("length", &lua::Binding::native<&length>).accessor<&haylen::animation2d::Chain2D::getMaxBend, &haylen::animation2d::Chain2D::setMaxBend>("maxBend").install();
}

} // namespace haylen::lua::animation2d
