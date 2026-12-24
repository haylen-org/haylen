#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <string_view>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/EnumNames.hpp"

struct lua_State;

namespace haylen::lua::graphics2d {

// The functions of `haylen.graphics2d` that draw groups as one image and masks of any shape.
class Group2DBinding final {
  public:
    static int beginGroup(lua_State* L);
    static int endGroup(lua_State* L);

    // Runs `pushMask(drawShape, options)` as three steps, so the function that draws the shape runs between them as a plain Lua call: the mask begins, the function draws its shape, and its content begins. A shape function that fails ends the mask it began, even when a protected call of the app catches the error.
    static int pushMask(lua_State* L);
    static int popMask(lua_State* L);

  private:
    // The state of one running `pushMask`, which a to-be-closed value on its stack holds. The closers stay in a table of the registry for the next calls, one for each level of masks that nest while their shapes draw, next to their metatable, which no script reaches.
    struct MaskCloser {
        bool busy = false;
        bool shapeOpen = false;

        // The groups and masks that the canvas had open before the mask.
        std::size_t outside = 0;
    };

    static constexpr std::array<std::string_view, 4> kGroupFields{"opacity", "dither", "filter", "mask"};
    static constexpr std::array<std::string_view, 4> kMaskOptionFields{"area", "gradient", "image", "mode"};

    // Reads the table of the mask of a group on top of the stack.
    static void readMask(lua_State* L, haylen::graphics2d::Renderer2D::GroupMask& mask);
    static constexpr std::array<std::string_view, 2> kMaskFields{"mode", "dither"};
    static constexpr const char* kClosersKey = "haylen.maskClosers";

    static int beginMask(lua_State* L);
    static int endMaskShape(lua_State* L);
    static void pushCloser(lua_State* L);
    static int closeMask(lua_State* L);
};

} // namespace haylen::lua::graphics2d
