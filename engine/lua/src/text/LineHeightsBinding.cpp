#include "text/LineHeightsBinding.hpp"

#include <lua.hpp>

#include <format>
#include <stdexcept>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::text {

int LineHeightsBinding::newLineHeights(lua_State* L) {
    const auto estimate = lua::Stack::read<float>(L, 1);
    const auto lines = lua_isnoneornil(L, 2) ? std::size_t{0} : lua::Stack::read<std::size_t>(L, 2);
    lua::Userdata::emplace<haylen::text::LineHeights>(L, std::make_shared<haylen::text::LineHeights>(estimate, lines));
    return 1;
}

int LineHeightsBinding::count(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::text::LineHeights>(L, 1).size());
    return 1;
}

int LineHeightsBinding::total(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::text::LineHeights>(L, 1).getTotal());
    return 1;
}

int LineHeightsBinding::getEstimate(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::text::LineHeights>(L, 1).getEstimate());
    return 1;
}

int LineHeightsBinding::setEstimate(lua_State* L) {
    lua::Userdata::check<haylen::text::LineHeights>(L, 1).setEstimate(lua::Stack::read<float>(L, 3));
    return 0;
}

int LineHeightsBinding::get(lua_State* L) {
    const haylen::text::LineHeights& heights = lua::Userdata::check<haylen::text::LineHeights>(L, 1);
    lua::Stack::push(L, heights.get(readLine(L, 2, heights.size())));
    return 1;
}

int LineHeightsBinding::set(lua_State* L) {
    haylen::text::LineHeights& heights = lua::Userdata::check<haylen::text::LineHeights>(L, 1);
    heights.set(readLine(L, 2, heights.size()), lua::Stack::read<float>(L, 3));
    return 0;
}

int LineHeightsBinding::measured(lua_State* L) {
    const haylen::text::LineHeights& heights = lua::Userdata::check<haylen::text::LineHeights>(L, 1);
    lua::Stack::push(L, heights.isMeasured(readLine(L, 2, heights.size())));
    return 1;
}

// The distance from the top of the first line to the top of a line, where the line after the last one gives the total.
int LineHeightsBinding::top(lua_State* L) {
    const haylen::text::LineHeights& heights = lua::Userdata::check<haylen::text::LineHeights>(L, 1);
    lua::Stack::push(L, heights.getTop(readLine(L, 2, heights.size() + 1)));
    return 1;
}

int LineHeightsBinding::lineAt(lua_State* L) {
    const haylen::text::LineHeights& heights = lua::Userdata::check<haylen::text::LineHeights>(L, 1);
    lua::Stack::push(L, heights.findLine(lua::Stack::read<double>(L, 2)) + 1);
    return 1;
}

// Replaces `removed` lines from a line with `added` lines of the estimated height, where the line after the last one adds lines at the end.
int LineHeightsBinding::splice(lua_State* L) {
    haylen::text::LineHeights& heights = lua::Userdata::check<haylen::text::LineHeights>(L, 1);
    const std::size_t line = readLine(L, 2, heights.size() + 1);
    heights.splice(line, lua::Stack::read<std::size_t>(L, 3), lua::Stack::read<std::size_t>(L, 4));
    return 0;
}

std::size_t LineHeightsBinding::readLine(lua_State* L, int index, std::size_t lines) {
    const auto line = lua::Stack::read<lua_Integer>(L, index);
    if (line < 1 || static_cast<std::size_t>(line) > lines) {
        throw std::out_of_range(std::format("Line {} lies outside the lines from 1 to {} of the view.", line, lines));
    }

    return static_cast<std::size_t>(line) - 1;
}

void LineHeightsBinding::install(lua_State* L) {
    // clang-format off
    lua::ClassBuilder<haylen::text::LineHeights>(L)
        .property("count", &lua::Binding::native<&count>)
        .property("total", &lua::Binding::native<&total>)
        .property("estimate", &lua::Binding::native<&getEstimate>, &lua::Binding::native<&setEstimate>)
        .function("get", &lua::Binding::native<&get>)
        .function("set", &lua::Binding::native<&set>)
        .function("measured", &lua::Binding::native<&measured>)
        .function("top", &lua::Binding::native<&top>)
        .function("lineAt", &lua::Binding::native<&lineAt>)
        .function("splice", &lua::Binding::native<&splice>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::text
