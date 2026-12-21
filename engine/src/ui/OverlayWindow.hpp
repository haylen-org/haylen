#pragma once

#include "haylen/math/Rect.hpp"
#include "haylen/ui/TargetId.hpp"

namespace haylen::ui {

class Context;

// The Dear ImGui window that an overlay draws in, over the windows of every GUI, at the frame its placement gives it. Its items keep the ids they would have in the window of the node that draws the overlay, so the focus and a press in progress stay on them while the overlay moves. An overlay that takes no input, such as a tooltip, lets the pointer through to what lies under it.
class OverlayWindow final {
  public:
    static void begin(Context& context, TargetId key, const math::Rect& frame, bool inputs);
    static void end(Context& context);
};

} // namespace haylen::ui
