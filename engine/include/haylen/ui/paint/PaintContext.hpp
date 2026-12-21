#pragma once

#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::ui {

class Context;

// What a node reads while it records its paint: the context of the UI with the theme, the fonts and the direction around the node, the rectangle the layout gave the node in the coordinates its draw list records in, which leave out the scrolls and the transforms around it, the same rectangle inside the padding of the style of the node, and the offset that moves those coordinates to the UI coordinates the node drew in this frame, for what the context keeps in UI coordinates, such as the corners of the surfaces around the node.
class PaintContext final {
  public:
    PaintContext(Context& uiContext, const math::Rect2D& area, const math::Insets& padding, math::Vec2 drawOffset) noexcept : context(uiContext), bounds(area), content(area.inset(padding)), offset(drawOffset) {}

    [[nodiscard]] Context& getContext() const noexcept {
        return context;
    }
    [[nodiscard]] const math::Rect2D& getBounds() const noexcept {
        return bounds;
    }
    [[nodiscard]] const math::Rect2D& getContent() const noexcept {
        return content;
    }
    [[nodiscard]] math::Vec2 getOffset() const noexcept {
        return offset;
    }

  private:
    Context& context;
    math::Rect2D bounds;
    math::Rect2D content;
    math::Vec2 offset;
};

} // namespace haylen::ui
