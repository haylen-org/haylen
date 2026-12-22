#include "haylen/ui/style/StyleBlock.hpp"

namespace haylen::ui {

// A border width or a padding takes room, so it reaches the layout, every value of the box reaches its paint, and the style properties of the kind reach what the node paints itself.
std::uint8_t StyleBlock::getReach() const noexcept {
    std::uint8_t reach = 0;
    if (!box.isEmpty()) {
        reach |= kReachBox;
    }

    if (box.hasLayoutValues() || text.hasLayoutValues()) {
        reach |= kReachLayout;
    }

    if (!text.isEmpty()) {
        reach |= kReachText;
    }

    if (!effects.isEmpty()) {
        reach |= kReachEffects;
    }

    if (!properties.empty()) {
        reach |= kReachPaint;
    }

    return reach;
}

} // namespace haylen::ui
