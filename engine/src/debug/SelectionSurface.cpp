#include "debug/SelectionSurface.hpp"

#include <array>
#include <optional>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Widgets.hpp"

namespace haylen::debug {

void SelectionSurface::Marks::clear() noexcept {
    points.clear();
    marks.clear();
}

void SelectionSurface::Marks::addLine(std::span<const math::Vec2> through, float width, math::Color color, bool closed) {
    add(closed ? Mark::Shape::ClosedLine : Mark::Shape::Line, through, width, color);
}

void SelectionSurface::Marks::addPolygon(std::span<const math::Vec2> corners, math::Color color) {
    add(Mark::Shape::Polygon, corners, 0.0F, color);
}

void SelectionSurface::Marks::addDisc(math::Vec2 center, float radius, math::Color color) {
    const std::array<math::Vec2, 1> point{center};
    add(Mark::Shape::Disc, point, radius, color);
}

void SelectionSurface::Marks::add(Mark::Shape shape, std::span<const math::Vec2> through, float size, math::Color color) {
    marks.push_back({.shape = shape, .first = static_cast<std::uint32_t>(points.size()), .count = static_cast<std::uint32_t>(through.size()), .size = size, .color = color});
    points.insert(points.end(), through.begin(), through.end());
}

void SelectionSurface::show(const Marks& next) {
    if (next == shown) {
        return;
    }

    shown.points.assign(next.points.begin(), next.points.end());
    shown.marks.assign(next.marks.begin(), next.marks.end());
    invalidatePaint();
}

// A press on the surface or a move of the focus gives it the focus, as the play area of a game takes it.
void SelectionSurface::render(ui::Context& context, const math::Rect2D&) {
    const math::Rect2D& area = getBounds();
    const ui::ItemStack::Id item = context.getId("##selection");
    ui::FocusNavigator& focus = context.getFocus();
    focus.addPlayArea(item, area);

    const std::optional<ui::PointerState::Press>& press = getPointerState().getPress();
    if (takeFocusRequest() || (press && press->began)) {
        ui::Widgets::focusItem(context, item, area);
    }

    focused = focus.getFocusedTarget() == item;
    ui::Widgets::showFocusRing(context, area, item, 0.0F);
}

bool SelectionSurface::describeAccessibility(ui::Context&, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::PlayArea;
    element.label = "Pick on the screen";
    element.actions = platform::AccessibilityElement::Activate;
    return true;
}

// The marks hold UI coordinates, which the paint moves into the coordinates of the layout of the node, in a list that keeps its storage for the next recording.
void SelectionSurface::paint(ui::PaintContext& paintContext, ui::Painter& painter) {
    const math::Vec2 offset = paintContext.getOffset();
    placed.clear();
    for (const math::Vec2 point : shown.points) {
        placed.push_back(point - offset);
    }

    for (const Marks::Mark& mark : shown.marks) {
        const std::span<const math::Vec2> through = std::span<const math::Vec2>(placed).subspan(mark.first, mark.count);
        switch (mark.shape) {
        case Marks::Mark::Shape::Line:
        case Marks::Mark::Shape::ClosedLine:
            painter.drawPolyline(through, {.width = mark.size, .color = mark.color, .join = graphics2d::Stroke2D::Join::Round, .cap = graphics2d::Stroke2D::Cap::Butt, .closed = mark.shape == Marks::Mark::Shape::ClosedLine});
            break;
        case Marks::Mark::Shape::Polygon:
            painter.drawPolygon(through, mark.color);
            break;
        case Marks::Mark::Shape::Disc:
            painter.drawShape({.kind = graphics2d::Shape2D::Kind::Ellipse, .bounds = math::Rect2D::fromCenter(through.front(), {mark.size * 2.0F, mark.size * 2.0F}), .color = mark.color});
            break;
        }
    }
}

} // namespace haylen::debug
