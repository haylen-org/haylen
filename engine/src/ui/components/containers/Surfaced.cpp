#include "ui/components/containers/Surfaced.hpp"

#include <optional>
#include <vector>

#include "haylen/math/Insets.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "haylen/ui/style/BoxStyle.hpp"
#include "haylen/ui/style/Corners.hpp"
#include "haylen/ui/style/Paint.hpp"

namespace haylen::ui {

math::Insets Surfaced::getPadding(Context& context) const {
    const math::Insets own = Linear::getPadding(context);
    const math::Insets image = Surfaces::getPadding(context, surface);
    const float panel = own == math::Insets{} ? context.getMetric(Theme::Metric::PanelPadding) : 0.0F;
    return {own.left + image.left + panel, own.top + image.top + panel, own.right + image.right + panel, own.bottom + image.bottom + panel};
}

void Surfaced::paint(PaintContext& paintContext, Painter& painter) {
    if (!glass) {
        return;
    }

    Context& context = paintContext.getContext();
    const std::optional<math::Color> border = bordered ? std::optional<math::Color>(context.getColor(Theme::Color::Border)) : std::nullopt;
    Surfaces::drawGlass(painter, context, paintContext.getBounds(), border, context.getMetric(Theme::Metric::PanelRadius));
}

void Surfaced::writeDefaultStyle(Context& context, ComponentStyle& style) const {
    Linear::writeDefaultStyle(context, style);
    if (glass) {
        return;
    }

    BoxStyle& box = style.getNode().getBase().box;
    box.background = std::vector<Paint>{Paint(fill), Paint(surface)};
    box.radius = Corners::all(context.getMetric(Theme::Metric::PanelRadius));
    if (bordered) {
        box.border.setAll({.width = context.getMetric(Theme::Metric::BorderWidth), .color = Paint(Theme::Color::Border)});
    }
}

// The nodes inside round their highlights concentric with the corners of the surface, which a surface that a theme paints with an image leaves to the image.
void Surfaced::render(Context& context, const math::Rect& bounds) {
    const math::Rect& box = getBounds();
    context.blockPointer(box);
    context.pushEnclosure(box, context.getSurface(surface) != nullptr && !glass ? 0.0F : context.getMetric(Theme::Metric::PanelRadius));
    Linear::render(context, bounds);
    context.popEnclosure();
}

} // namespace haylen::ui
