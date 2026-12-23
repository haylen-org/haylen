#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/3d/graphics/Text3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::Text3D> {
    static constexpr const char* kName = "haylen.Text3D";
    using Storage = std::shared_ptr<haylen::graphics3d::Text3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `Text3D` class of `haylen.graphics3d`, whose properties are the options that `world:addText` takes. A text keeps its render world alive.
class Text3DBinding final {
  public:
    static void install(lua_State* L);

    // Adds a text to the render world with `world:addText(options)`.
    static int addText(lua_State* L);

    // Draws a `text3d` component in a font or a family made in code with `graphics3d.setFont(component, font)`.
    static int setComponentFont(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 10> kFields{"text", "font", "style", "richText", "path", "anchor", "color", "transform", "followsTextScale", "followsContrast"};

    // Reads the style table of `drawText` with its `colors` into the options.
    static void readStyle(lua_State* L, int index, haylen::graphics3d::Text3D::Options& options);

    static int getText(lua_State* L);
    static int setText(lua_State* L);
    static int getFont(lua_State* L);
    static int setFont(lua_State* L);
    static int getRichText(lua_State* L);
    static int setRichText(lua_State* L);
    static int getPath(lua_State* L);
    static int setPath(lua_State* L);
    static int setStyle(lua_State* L);
};

} // namespace haylen::lua::graphics3d
