#pragma once

#include <optional>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/Backend.hpp"

namespace haylen::ui {

class Context;

// The fade of an area that scrolls: along each edge where content continues past the area, the content fades out to transparent over the theme metric `scrollFade`, so whatever lies below it shows through and the player sees that the area has more. A fade grows in as the content moves away from its end and is gone once the content rests at that end.
class ScrollFade final {
  public:
    // Fades what the window being built draws until `end` over the box of the content, where `before` is how far the content continues past its top or left edge and `after` past its bottom or right edge. Returns whether it faded anything, which only then needs `end`, so content that rests at both ends costs nothing.
    [[nodiscard]] static bool begin(Context& context, const math::Rect2D& box, bool horizontal, double before, double after);
    static void end(Context& context);

    // Returns the fade that `begin` starts, as it lies on the screen, for content whose parts fade in different ways, or nothing while the content rests at both ends.
    [[nodiscard]] static std::optional<Backend::Fade> place(Context& context, const math::Rect2D& box, bool horizontal, double before, double after);

    // Returns the fade of the edges of the box in its own units for content that continues `before` its top or left edge and `after` its bottom or right edge, or nothing while the content rests at both ends, for a fade that a painter records.
    [[nodiscard]] static std::optional<graphics2d::Renderer2D::Fade> getEdges(Context& context, const math::Rect2D& box, bool horizontal, double before, double after);

    // Returns whether two fades that a look keeps fade the same edges as strongly, so the look paints again only when one changed.
    [[nodiscard]] static bool isSame(const std::optional<graphics2d::Renderer2D::Fade>& first, const std::optional<graphics2d::Renderer2D::Fade>& second) noexcept;
};

} // namespace haylen::ui
