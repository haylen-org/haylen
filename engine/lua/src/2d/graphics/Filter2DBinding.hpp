#pragma once

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <string_view>

#include "haylen/2d/graphics/Filter2D.hpp"

namespace haylen::lua::graphics2d {

// Reads the filters of `haylen.graphics2d`: a list of functions, each a table with one key that names the function, such as `{{blur = 4}, {saturate = 0.5}, {dropShadow = {y = 4, blur = 8, color = '#66000000'}}}`, whose blur is a radius or the table of a radius that changes over the group.
class Filter2DBinding final {
  public:
    // Reads the list on top of the stack as the option named `field` and folds its functions in their order.
    [[nodiscard]] static haylen::graphics2d::Filter2D read(lua_State* L, std::string_view field);

  private:
    static constexpr std::array<std::string_view, 4> kShadowFields{"x", "y", "blur", "color"};

    // Reads the function of the table on top of the stack, the item at the place `item` of the list.
    [[nodiscard]] static haylen::graphics2d::Filter2D::Function readFunction(lua_State* L, std::string_view field, lua_Integer item);

    // Counts every key of the table on top of the stack, those of its list and the others.
    [[nodiscard]] static std::size_t countKeys(lua_State* L);
    static void readShadow(lua_State* L, haylen::graphics2d::Filter2D::DropShadow& shadow);
    static void readMatrix(lua_State* L, haylen::graphics2d::Filter2D::ColorMatrix& matrix);
};

} // namespace haylen::lua::graphics2d
