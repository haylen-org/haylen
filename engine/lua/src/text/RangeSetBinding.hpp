#pragma once

#include <array>
#include <memory>
#include <string_view>
#include <vector>

#include "haylen/lua/Type.hpp"
#include "haylen/text/RangeSet.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::text::RangeSet> {
    static constexpr const char* kName = "haylen.RangeSet";
    using Storage = std::shared_ptr<haylen::text::RangeSet>;
};

} // namespace haylen::lua

namespace haylen::lua::text {

// Installs the `RangeSet` class of `haylen.text`: ranges of a text with a whole number each, such as diagnostics or the matches of a search, that follow the edits of the text.
class RangeSetBinding final {
  public:
    static void install(lua_State* L);

    // Makes an empty set with `newRangeSet()`.
    static int newRangeSet(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 3> kRangeFields{"from", "to", "value"};

    static int size(lua_State* L);
    static int add(lua_State* L);
    static int replace(lua_State* L);
    static int clear(lua_State* L);
    static int find(lua_State* L);
    static int starting(lua_State* L);
    static int map(lua_State* L);

    static void pushRanges(lua_State* L, const std::vector<haylen::text::RangeSet::Range>& ranges);
};

} // namespace haylen::lua::text
