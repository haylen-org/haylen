#pragma once

#include "haylen/debug/Picking.hpp"
#include "haylen/math/Vec2.hpp"

struct lua_State;

namespace haylen::graphics2d {
class Renderer2D;
struct Sprite2D;
} // namespace haylen::graphics2d

namespace haylen::lua::graphics2d {

// Installs the `Sprite2D` class of `haylen.graphics2d`, whose properties write straight into the sprite that `draw` submits.
class Sprite2DBinding final {
  public:
    static void install(lua_State* L);

    // Where a sprite draws for the picking of the inspector: the rectangle of its size, or of the natural size when it names none, around its pivot, placed by its position, rotation and scale in the coordinates of the canvas.
    [[nodiscard]] static haylen::debug::Picking::Placement place(const haylen::graphics2d::Sprite2D& sprite, haylen::math::Vec2 naturalSize);

  private:
    // Pushes a material or a texture of the sprite, or nil for an empty one, and reads one back, where nil empties it.
    template <typename Handle> static int pushHandle(lua_State* L, const Handle& handle);
    template <typename Handle> [[nodiscard]] static Handle readHandle(lua_State* L, int index);

    // A source or a texture that a script sets takes the sprite off the outline of the frame it showed.
    static int getSource(lua_State* L);
    static int setSource(lua_State* L);
    static int getTexture(lua_State* L);
    static int setTexture(lua_State* L);
    static int outline(lua_State* L);
    static int getMaterial(lua_State* L);
    static int setMaterial(lua_State* L);
    static int getPartMask(lua_State* L);
    static int setPartMask(lua_State* L);
    static int getNormalMap(lua_State* L);
    static int setNormalMap(lua_State* L);
    static int draw(lua_State* L);

    // Offers the sprite at index 1, which the renderer just drew, to the picking of the inspector, tagged by its address.
    static void offerPick(lua_State* L, haylen::graphics2d::Renderer2D& renderer, const haylen::graphics2d::Sprite2D& sprite);
};

} // namespace haylen::lua::graphics2d
