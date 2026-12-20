#pragma once

#include <cstddef>
#include <memory>

#include "haylen/lua/Type.hpp"
#include "haylen/text/LineHeights.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::text::LineHeights> {
    static constexpr const char* kName = "haylen.LineHeights";
    using Storage = std::shared_ptr<haylen::text::LineHeights>;
};

} // namespace haylen::lua

namespace haylen::lua::text {

// Installs the `LineHeights` class of `haylen.text`: the heights of the lines of a view, measured or estimated, where lines count from 1.
class LineHeightsBinding final {
  public:
    static void install(lua_State* L);

    // Makes the heights of `count` lines of the estimated height with `newLineHeights(estimate, count)`.
    static int newLineHeights(lua_State* L);

  private:
    static int count(lua_State* L);
    static int total(lua_State* L);
    static int getEstimate(lua_State* L);
    static int setEstimate(lua_State* L);
    static int get(lua_State* L);
    static int set(lua_State* L);
    static int measured(lua_State* L);
    static int top(lua_State* L);
    static int lineAt(lua_State* L);
    static int splice(lua_State* L);

    [[nodiscard]] static std::size_t readLine(lua_State* L, int index, std::size_t lines);
};

} // namespace haylen::lua::text
