#pragma once

#include <lua.hpp>

#include <array>
#include <optional>
#include <string_view>

#include "haylen/2d/graphics/BlurMap2D.hpp"

namespace haylen::lua::graphics2d {

// Reads and pushes the option `blur` of the draws of `haylen.graphics2d`: one radius, or a table of a radius that changes over an area, such as `{kind = 'linear', from = {0, 0}, to = {0, 1}, stops = {{0, 24}, {1, 0}}}`.
class BlurMap2DBinding final {
  public:
    // Reads the value on top of the stack as the option named `field` into the radius or into the map, and clears the other one. Raises an error for an unknown key and throws `std::invalid_argument` for a map that `BlurMap2D::check` refuses.
    static void read(lua_State* L, std::string_view field, float& radius, std::optional<haylen::graphics2d::BlurMap2D>& map);

    // Pushes the radius, or the table of the map, whose stops take the radius into theirs as Gaussian blurs add up.
    static void push(lua_State* L, float radius, const std::optional<haylen::graphics2d::BlurMap2D>& map);

  private:
    static constexpr std::array<std::string_view, 9> kFields{"kind", "edge", "from", "to", "center", "reach", "stops", "image", "area"};

    static void readField(lua_State* L, std::string_view key, haylen::graphics2d::BlurMap2D& map);
    static void readStops(lua_State* L, haylen::graphics2d::BlurMap2D& map);
    static void pushStops(lua_State* L, float radius, const haylen::graphics2d::BlurMap2D& map);
};

} // namespace haylen::lua::graphics2d
