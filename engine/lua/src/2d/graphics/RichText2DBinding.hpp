#pragma once

#include <array>
#include <string_view>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/text/RichText.hpp"

struct lua_State;

namespace haylen::lua::graphics2d {

// The functions of rich text that take the options of a 2D draw: `drawRichText` and `drawRichTextOnPath` of `haylen.graphics2d`, each for markup or for a `RichText`, and `measureRichText` of `haylen.text`.
class RichText2DBinding final {
  public:
    static int drawRichText(lua_State* L);
    static int drawRichTextOnPath(lua_State* L);
    static int measureRichText(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 2> kDrawFields{"scale", "tint"};
    static constexpr std::array<std::string_view, 1> kTintFields{"tint"};

    // Returns the rich text that the text plugin keeps for the markup of an immediate draw or measure with the options at the index.
    [[nodiscard]] static haylen::text::RichText& getDrawnText(lua_State* L, int options);

    // Reads the tint of a rich text draw, which multiplies every color of the text.
    [[nodiscard]] static haylen::math::Color readTint(lua_State* L, int index);

    // Reads the options of the draw of a `RichText`: the scale of the block from its top-left corner, the tint of every color and the draw order.
    [[nodiscard]] static haylen::graphics2d::Renderer2D::RichTextDraw readDraw(lua_State* L, int index);
};

} // namespace haylen::lua::graphics2d
