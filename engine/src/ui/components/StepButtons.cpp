#include "ui/components/StepButtons.hpp"

#include <algorithm>

#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"

namespace haylen::ui {

StepButtons StepButtons::place(const Context& context, const math::Rect2D& bounds, const Options& options) {
    const float side = std::min(context.getMetric(Theme::Metric::ControlHeight), bounds.height);
    const float wanted = (side + options.gap) * 2.0F;
    const float room = bounds.width * (1.0F - options.valueShare);
    const float scale = wanted > room ? room / wanted : 1.0F;
    const float density = context.getBackend().getDensity().x;
    const float width = LayoutContext::floorTo(side * scale, density);
    const float inset = width + LayoutContext::floorTo(options.gap * scale, density);

    return {
        .previous = context.mirror({bounds.x, bounds.y, width, bounds.height}, bounds),
        .next = context.mirror({bounds.getRight() - width, bounds.y, width, bounds.height}, bounds),
        .value = {bounds.x + inset, bounds.y, bounds.width - inset * 2.0F, bounds.height},
    };
}

} // namespace haylen::ui
