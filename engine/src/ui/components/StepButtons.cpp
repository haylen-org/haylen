#include "ui/components/StepButtons.hpp"

#include <algorithm>
#include <cmath>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/Theme.hpp"

namespace haylen::ui {

StepButtons StepButtons::place(const Context& context, const math::Rect2D& bounds, const Options& options) {
    const float side = std::min(context.getMetric(Theme::Metric::ControlHeight), bounds.height);
    const float wanted = (side + options.gap) * 2.0F;
    const float room = bounds.width * (1.0F - options.valueShare);
    const float scale = wanted > room ? room / wanted : 1.0F;
    const float width = std::floor(side * scale);
    const float inset = width + std::floor(options.gap * scale);

    return {
        .previous = context.mirror({bounds.x, bounds.y, width, bounds.height}, bounds),
        .next = context.mirror({bounds.getRight() - width, bounds.y, width, bounds.height}, bounds),
        .value = {bounds.x + inset, bounds.y, bounds.width - inset * 2.0F, bounds.height},
    };
}

} // namespace haylen::ui
