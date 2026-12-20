#pragma once

#include <memory>

#include "haylen/lua/Type.hpp"
#include "haylen/text/Layout.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<const haylen::text::Layout> {
    static constexpr const char* kName = "haylen.TextLayout";
    using Storage = std::shared_ptr<const haylen::text::Layout>;
};

} // namespace haylen::lua

namespace haylen::lua::text {

// Installs the `TextLayout` class of `haylen.text`, a text shaped once that `graphics2d.drawText` draws every frame without shaping it again.
class LayoutBinding final {
  public:
    static void install(lua_State* L);

    // Lays text out with `layout(font, text, style)`, where the font is a `Font`, a `FontFamily` or `nil` for the default font, and keeps the font alive as long as the layout.
    static int layout(lua_State* L);

  private:
    static int size(lua_State* L);
    static int width(lua_State* L);
    static int height(lua_State* L);
    static int lineCount(lua_State* L);
    static int minimumWidth(lua_State* L);
    static int characterCount(lua_State* L);
    static int waitingForFonts(lua_State* L);
};

} // namespace haylen::lua::text
