#include "text/RangeSetBinding.hpp"

#include <lua.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <utility>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/Userdata.hpp"
#include "text/BufferBinding.hpp"
#include "text/DocumentBinding.hpp"

namespace haylen::lua::text {

int RangeSetBinding::newRangeSet(lua_State* L) {
    lua::Userdata::emplace<haylen::text::RangeSet>(L, std::make_shared<haylen::text::RangeSet>());
    return 1;
}

int RangeSetBinding::size(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::text::RangeSet>(L, 1).size());
    return 1;
}

int RangeSetBinding::add(lua_State* L) {
    haylen::text::RangeSet& set = lua::Userdata::check<haylen::text::RangeSet>(L, 1);
    const auto from = lua::Stack::read<std::size_t>(L, 2);
    const auto to = lua::Stack::read<std::size_t>(L, 3);
    const auto value = lua_isnoneornil(L, 4) ? std::uint32_t{0} : lua::Stack::read<std::uint32_t>(L, 4);
    set.add({.from = from, .to = to, .value = value});
    return 0;
}

// Replaces the ranges that start from `begin` up to `end` with a list of `{from, to, value}` tables that start there too.
int RangeSetBinding::replace(lua_State* L) {
    haylen::text::RangeSet& set = lua::Userdata::check<haylen::text::RangeSet>(L, 1);
    const auto begin = lua::Stack::read<std::size_t>(L, 2);
    const auto end = lua::Stack::read<std::size_t>(L, 3);
    luaL_checktype(L, 4, LUA_TTABLE);
    std::vector<haylen::text::RangeSet::Range> ranges;
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, 4));
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_rawgeti(L, 4, item);
        lua::Table::requireItemType(L, "ranges", item, LUA_TTABLE);
        lua::Table::checkFields(L, -1, {kRangeFields});
        haylen::text::RangeSet::Range range;
        lua::Table::readField(L, -1, "from", range.from);
        range.to = range.from;
        lua::Table::readField(L, -1, "to", range.to);
        lua::Table::readField(L, -1, "value", range.value);
        ranges.push_back(range);
        lua_pop(L, 1);
    }

    set.replace(begin, end, ranges);
    return 0;
}

int RangeSetBinding::clear(lua_State* L) {
    lua::Userdata::check<haylen::text::RangeSet>(L, 1).clear();
    return 0;
}

// Lists the ranges that overlap the range from `from` to `to`, or that are empty and stand inside it.
int RangeSetBinding::find(lua_State* L) {
    const haylen::text::RangeSet& set = lua::Userdata::check<haylen::text::RangeSet>(L, 1);
    std::vector<haylen::text::RangeSet::Range> found;
    set.findOverlapping(lua::Stack::read<std::size_t>(L, 2), lua::Stack::read<std::size_t>(L, 3), found);
    pushRanges(L, found);
    return 1;
}

// Lists the ranges that start from `from` up to `to`.
int RangeSetBinding::starting(lua_State* L) {
    const haylen::text::RangeSet& set = lua::Userdata::check<haylen::text::RangeSet>(L, 1);
    std::vector<haylen::text::RangeSet::Range> found;
    set.findStarting(lua::Stack::read<std::size_t>(L, 2), lua::Stack::read<std::size_t>(L, 3), found);
    pushRanges(L, found);
    return 1;
}

// Maps the ranges through the event of a change of a text buffer, which holds its changes and the document before them.
int RangeSetBinding::map(lua_State* L) {
    haylen::text::RangeSet& set = lua::Userdata::check<haylen::text::RangeSet>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    lua_getfield(L, 2, "before");
    const std::size_t length = lua::Userdata::check<haylen::text::Document>(L, -1).size();
    lua_pop(L, 1);
    lua_getfield(L, 2, "changes");
    const haylen::text::ChangeSet changes = BufferBinding::readChanges(L, length);
    lua_pop(L, 1);
    set.map(changes);
    return 0;
}

void RangeSetBinding::pushRanges(lua_State* L, const std::vector<haylen::text::RangeSet::Range>& ranges) {
    lua_createtable(L, static_cast<int>(ranges.size()), 0);
    lua_Integer item = 1;
    for (const haylen::text::RangeSet::Range& range : ranges) {
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, range.from);
        lua_setfield(L, -2, "from");
        lua::Stack::push(L, range.to);
        lua_setfield(L, -2, "to");
        lua::Stack::push(L, range.value);
        lua_setfield(L, -2, "value");
        lua_rawseti(L, -2, item++);
    }
}

void RangeSetBinding::install(lua_State* L) {
    // clang-format off
    lua::ClassBuilder<haylen::text::RangeSet>(L)
        .property("size", &lua::Binding::native<&size>)
        .function("add", &lua::Binding::native<&add>)
        .function("replace", &lua::Binding::native<&replace>)
        .function("clear", &lua::Binding::native<&clear>)
        .function("find", &lua::Binding::native<&find>)
        .function("starting", &lua::Binding::native<&starting>)
        .function("map", &lua::Binding::native<&map>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::text
