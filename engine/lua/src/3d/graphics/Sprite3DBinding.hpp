#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/3d/graphics/Sprite3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::Sprite3D> {
    static constexpr const char* kName = "haylen.Sprite3D";
    using Storage = std::shared_ptr<haylen::graphics3d::Sprite3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `Sprite3D` class of `haylen.graphics3d`, whose properties are the options that `world:addSprite` takes. A sprite keeps its render world alive.
class Sprite3DBinding final {
  public:
    static void install(lua_State* L);

    // Adds a sprite to the render world with `world:addSprite(options)`.
    static int addSprite(lua_State* L);

    // Shows a texture in a `sprite3d` component with `graphics3d.setTexture(component, texture)`.
    static int setTexture(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 11> kFields{"texture", "frame", "size", "pivot", "rotation", "flipHorizontal", "flipVertical", "color", "alphaMode", "alphaCutoff", "transform"};

    // The fields of a frame, with those that the frames of an animation or an atlas hold besides them.
    static constexpr std::array<std::string_view, 10> kFrameFields{"source", "offset", "originalSize", "pivot", "duration", "ticks", "boxes", "points", "events", "outline"};

    // Reads a frame from a table, such as one of `animation:frameData` or `atlas:frame`, or from a rectangle of the texture.
    [[nodiscard]] static haylen::graphics3d::Sprite3D::Frame readFrame(lua_State* L, int index);
    static int getFrame(lua_State* L);
    static int setFrame(lua_State* L);
};

} // namespace haylen::lua::graphics3d
