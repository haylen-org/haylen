#pragma once

#include "haylen/math/Rect2D.hpp"

namespace haylen::ui {

class Context;
class Scroller;

// The look of content that a scroll of `ScrollPhysics::Stretch` pulls past an end: the content rests at that end and stretches along the axis away from the edge it is pulled from, by the share of the view that the pull reaches, while the content of other physics moves past the end.
class ScrollStretch final {
  public:
    // Returns how far the content shows from its start, which stays within the range while it stretches.
    [[nodiscard]] static double getShownOffset(const Scroller& scroller) noexcept;

    // Stretches what the area draws until `end` over its box, whose content starts at its right edge when it is `mirrored`. Returns whether it stretched anything, which only then needs `end`.
    [[nodiscard]] static bool begin(Context& context, const Scroller& scroller, const math::Rect2D& box, bool horizontal, bool mirrored);
    static void end(Context& context);
};

} // namespace haylen::ui
