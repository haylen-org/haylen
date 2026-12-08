#pragma once

#include <array>
#include <optional>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/Box2D.hpp"
#include "haylen/core/EnumNames.hpp"

struct lua_State;

namespace haylen::core {

template <> struct EnumNames<haylen::graphics2d::Box2D::CornerShape> {
    static std::optional<haylen::graphics2d::Box2D::CornerShape> fromName(std::string_view name) {
        return haylen::graphics2d::Box2D::cornerShapeFromName(name);
    }
    static std::string_view name(haylen::graphics2d::Box2D::CornerShape value) {
        return haylen::graphics2d::Box2D::cornerShapeName(value);
    }
};

template <> struct EnumNames<haylen::graphics2d::Box2D::BorderStyle> {
    static std::optional<haylen::graphics2d::Box2D::BorderStyle> fromName(std::string_view name) {
        return haylen::graphics2d::Box2D::borderStyleFromName(name);
    }
    static std::string_view name(haylen::graphics2d::Box2D::BorderStyle value) {
        return haylen::graphics2d::Box2D::borderStyleName(value);
    }
};

template <> struct EnumNames<haylen::graphics2d::Box2D::BorderAlign> {
    static std::optional<haylen::graphics2d::Box2D::BorderAlign> fromName(std::string_view name) {
        return haylen::graphics2d::Box2D::borderAlignFromName(name);
    }
    static std::string_view name(haylen::graphics2d::Box2D::BorderAlign value) {
        return haylen::graphics2d::Box2D::borderAlignName(value);
    }
};

} // namespace haylen::core

namespace haylen::lua::graphics2d {

// The function of `haylen.graphics2d` that draws boxes.
class BoxBinding final {
  public:
    // Draws a box with `drawBox(rect, {background, border, radius, cornerShape, shadows, outline, layer, depth, ...})`.
    static int drawBox(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 6> kBoxFields{"background", "border", "radius", "cornerShape", "shadows", "outline"};
    static constexpr std::array<std::string_view, 10> kBorderFields{"width", "color", "style", "align", "dash", "gap", "top", "right", "bottom", "left"};
    static constexpr std::array<std::string_view, 2> kSideFields{"width", "color"};
    static constexpr std::array<std::string_view, 6> kShadowFields{"x", "y", "blur", "spread", "color", "inset"};
    static constexpr std::array<std::string_view, 6> kOutlineFields{"width", "color", "style", "offset", "dash", "gap"};

    // The sides of the border in the order of `Box2D::Border::sides`.
    static constexpr std::array<std::string_view, 4> kSideNames{"top", "right", "bottom", "left"};

    // Kept from draw to draw on the frame thread, so the shadows of a box allocate nothing once they have grown.
    inline static haylen::graphics2d::Box2D scratch;

    // Returns the box to its defaults, keeping the room of its shadows.
    static void reset(haylen::graphics2d::Box2D& box) noexcept;

    // Tells whether the table at the index is a gradient, which names its stops or its colors, rather than a color.
    [[nodiscard]] static bool isGradient(lua_State* L, int index);

    // Each reads the value of the option on top of the stack.
    static void readBackground(lua_State* L, haylen::graphics2d::Box2D::Paint& paint);
    static void readBorder(lua_State* L, haylen::graphics2d::Box2D::Border& border);
    static void readSide(lua_State* L, std::string_view name, haylen::graphics2d::Box2D::Side& side);
    static void readRadius(lua_State* L, std::array<haylen::graphics2d::Box2D::Corner, 4>& corners);
    static void readCornerRadius(lua_State* L, haylen::graphics2d::Box2D::Corner& corner);
    static void readCornerShape(lua_State* L, std::array<haylen::graphics2d::Box2D::Corner, 4>& corners);
    static void readCornerShapeValue(lua_State* L, haylen::graphics2d::Box2D::Corner& corner);
    static void readShadows(lua_State* L, std::vector<haylen::graphics2d::Box2D::Shadow>& shadows);
    static void readOutline(lua_State* L, haylen::graphics2d::Box2D::Outline& outline);
};

} // namespace haylen::lua::graphics2d
