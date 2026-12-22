#include "ui/PresentationView.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <optional>
#include <utility>

#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/Screen.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/input/GestureArena.hpp"
#include "haylen/ui/input/PointerRegion.hpp"
#include "haylen/ui/layers/GuiLayer.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/Painter.hpp"

namespace haylen::ui {

PresentationView::PresentationView(Backend& drawing, Context& drawingContext, GuiLayer& pointerLayer) : backend(drawing), context(drawingContext), layer(pointerLayer) {}

// The anchor of a popover counts only while its node drew in this frame or the last one, so a popover whose control went away floats in the middle.
Presentation::Frame PresentationView::prepare(Presentation& presentation, Gui& gui) {
    Presentation::Frame frame{
        .display = backend.getDisplayRect(),
        .safe = backend.getSafeRect(),
        .pointsPerUnit = backend.getPointsPerUnit(),
        .radius = context.getMetric(Theme::Metric::PanelRadius),
        .rightToLeft = context.isRightToLeft(),
    };

    if (const std::optional<Region>& anchor = presentation.getOptions().anchor; anchor && anchor->gui) {
        const Component* node = anchor->gui->find(anchor->node);
        if (node != nullptr && node->getDrawnFrame() + 1 >= context.getFrame() && !node->getBounds().isEmpty()) {
            frame.anchor = node->getUnliftedBounds();
        }
    }

    const float width = presentation.getAreaWidth(frame);
    frame.contentHeight = gui.measure(context, width).y;
    presentation.lastFrame = frame;
    return frame;
}

// A presentation moves across the width of its surface and down by the room under the top of what rises.
Transform PresentationView::getPose(const Presentation::Layout& layout, const Navigation::Look& look) const {
    const math::Rect2D display = backend.getDisplayRect();
    const float width = layout.surface.isEmpty() ? layout.area.width : layout.surface.width;
    const float top = layout.surface.isEmpty() ? layout.area.y : std::min(layout.area.y, layout.surface.y);
    return look.pose(width, display.getBottom() - top, context.isRightToLeft());
}

void PresentationView::drawChrome(Presentation& presentation, const Presentation::Layout& layout, const Navigation::Look& look, const Transform& pose, bool interactive) {
    const float shown = 1.0F - look.distance;
    const Presentation::Style style = presentation.getStyle();
    const bool floating = style == Presentation::Style::Popover && !layout.compact;
    const math::Vec2 offset = pose.offset;
    // The chrome moves and fades with the screen every frame, so it records into lists of the frame that play under the screen, the surface posed around its center as the screen is.
    if (presentation.isModal() && style != Presentation::Style::FullScreen && !floating) {
        DrawList& backdrop = context.getFrameDrawList();
        Painter painter(backdrop);
        paintBackdrop(painter, shown);
        context.play(backdrop);
    }

    DrawList& chrome = context.getFrameDrawList();
    Painter painter(chrome);
    paintSurface(painter, presentation, layout, offset);
    const Transform shape{.scale = pose.scale, .opacity = pose.opacity, .tint = pose.tint};
    const bool reshaped = shape.isReshaping();
    if (reshaped) {
        context.pushReshape(shape, layout.surface.translated(offset).getCenter());
    }

    context.play(chrome);
    if (reshaped) {
        context.popReshape();
    }

    if (!interactive) {
        return;
    }

    // The backdrop of a modal presentation takes the presses that reach no part of it, the surface takes the presses that no control of the screen takes, so a drag on its empty parts moves it, and the grabber takes its own press, which cycles the detents. While the presentation moves in or out, they only keep the pointer from what lies under them.
    const math::Rect2D surface = layout.surface.translated(offset);
    const std::optional<Panes::Id> pane = context.getPointerPane();
    presentation.backdropRegion->setInterest(look.inert ? GestureInterest{} : GestureInterest{.tap = true});
    if (presentation.isModal()) {
        layer.showRegion(presentation.backdropRegion, backend.getLiftedDisplayRect(), pane);
    }

    const bool card = presentation.isCard(*presentation.lastFrame);
    const bool sheet = style == Presentation::Style::Sheet || (style == Presentation::Style::Popover && layout.compact);
    const bool drawer = style == Presentation::Style::Drawer;
    const bool movable = !look.inert && (sheet || card || drawer) && (presentation.getOptions().detents.size() > 1 || presentation.isDismissible());
    presentation.surfaceRegion->setInterest(movable ? GestureInterest{.pansHorizontally = drawer, .pansVertically = !drawer} : GestureInterest{});
    if (!surface.isEmpty()) {
        layer.showRegion(presentation.surfaceRegion, surface, pane);
    }

    if (!look.inert) {
        followRegions(presentation, layout, look, offset, surface, pane);
    }

    for (const std::shared_ptr<PointerRegion>& region : {presentation.backdropRegion, presentation.surfaceRegion, presentation.grabberRegion}) {
        region->getState().settle();
    }
}

// The grabber cycles the detents on a tap, a drag of the surface or the grabber moves the presentation and a press on the backdrop dismisses it.
void PresentationView::followRegions(Presentation& presentation, const Presentation::Layout& layout, const Navigation::Look& look, math::Vec2 offset, const math::Rect2D& surface, std::optional<Panes::Id> pane) {
    if (!layout.grabber.isEmpty()) {
        const math::Rect2D grabber = layout.grabber.translated(offset);
        const math::Rect2D reach = math::Rect2D::fromCenter(grabber.getCenter(), {grabber.width * 2.0F, Presentation::kGrabberBand});
        presentation.grabberRegion->setInterest({.tap = true, .pansVertically = true});
        layer.showRegion(presentation.grabberRegion, reach, pane);
        const std::optional<PointerState::Press>& press = presentation.grabberRegion->getState().getPress();
        const bool clicked = press && press->tapped && press->over == PointerRegion::kWhole;
        context.pushId(&presentation);
        const ItemStack::Id item = context.getId("##grabber");
        context.popId();
        AccessibilityTree& tree = context.getAccessibility();
        tree.addButton(context, item, reach, "Sheet grabber");
        const bool pressed = clicked || tree.takePress(item);
        if (pressed && !presentation.dragging) {
            requests.cycled = presentation.weak_from_this();
        }
    }

    followDrag(presentation);
    followBackdrop(presentation, layout.surface.isEmpty() ? layout.surface : surface, look);
}

void PresentationView::paintBackdrop(Painter& painter, float shown) {
    const math::Rect2D display = backend.getLiftedDisplayRect();
    const math::Color dim = context.getColor(Theme::Color::Overlay);
    painter.drawShape({.bounds = display, .color = dim.withAlpha(dim.a * shown)});
}

// The surface moves with its screen, a floating card or popover casts the shadow of the theme, and a sheet shows its grabber in the band along its top.
void PresentationView::paintSurface(Painter& painter, const Presentation& presentation, const Presentation::Layout& layout, math::Vec2 offset) {
    if (layout.surface.isEmpty()) {
        return;
    }

    const Presentation::Style style = presentation.getStyle();
    const Theme::Color role = style == Presentation::Style::FullScreen ? Theme::Color::Background : Theme::Color::Panel;
    const math::Color color = presentation.getOptions().color.value_or(context.getColor(role));
    const math::Rect2D surface = layout.surface.translated(offset);
    const bool card = presentation.isCard(*presentation.lastFrame);
    if (card || (style == Presentation::Style::Popover && !layout.compact)) {
        Surfaces::drawShadow(painter, context, surface, layout.radii[0]);
    }

    painter.drawShape({.bounds = surface, .radii = layout.radii, .color = color});
    if (layout.arrow) {
        Presentation::Layout moved = layout;
        moved.arrow = *layout.arrow + offset;
        paintArrow(painter, moved, color);
    }

    if (!layout.grabber.isEmpty()) {
        const math::Color ink = context.getColor(Theme::Color::TextMuted);
        const math::Rect2D grabber = layout.grabber.translated(offset);
        Surfaces::fill(painter, grabber, ink.withAlpha(ink.a * 0.5F), grabber.height * 0.5F);
    }
}

// The arrow is a triangle from the edge of the popover to the middle of its anchor, overlapping the surface by a unit so no seam shows between them. Its sides meet at a right angle at the tip, so it is the half of a square turned by 45 degrees that the clip keeps between the tip and the base.
void PresentationView::paintArrow(Painter& painter, const Presentation::Layout& layout, math::Color color) {
    const math::Vec2 tip = *layout.arrow;
    const float reach = Presentation::kArrowSize + 1.0F;
    const float toward = layout.arrowUp ? 1.0F : -1.0F;
    const math::Vec2 base{tip.x, tip.y + toward * reach};
    const float side = reach * std::numbers::sqrt2_v<float>;
    painter.pushClip(math::Rect2D::fromMinMax({tip.x - reach, std::min(tip.y, base.y)}, {tip.x + reach, std::max(tip.y, base.y)}));
    painter.drawShape({.bounds = math::Rect2D::fromCenter(base, {side, side}), .rotation = std::numbers::pi_v<float> * 0.25F, .color = color});
    painter.popClip();
}

float PresentationView::getDragDistance(const Presentation& presentation, math::Vec2 dragged) const {
    if (presentation.getStyle() != Presentation::Style::Drawer) {
        return dragged.y;
    }

    return context.isRightToLeft() ? dragged.x : -dragged.x;
}

// The gesture arena gives a press on the surface or the grabber to the drag once it travels past the slop along the axis the surface closes on, and the drag moves the surface from where it showed, with a speed that follows the last moments of the motion. The drag ends when the press lets go, which the next update settles.
void PresentationView::followDrag(Presentation& presentation) {
    for (const std::shared_ptr<PointerRegion>& region : {presentation.surfaceRegion, presentation.grabberRegion}) {
        const std::optional<PointerState::Press>& press = region->getState().getPress();
        const bool panning = press && press->isHeld() && (press->won == GestureArena::Gesture::PanVertical || press->won == GestureArena::Gesture::PanHorizontal);
        if (!panning) {
            continue;
        }

        if (!presentation.dragging) {
            presentation.dragStart = presentation.offset;
        }

        const float distance = presentation.dragStart + getDragDistance(presentation, press->position - press->start);
        const float seconds = std::max(context.getDeltaSeconds(), 1.0e-4F);
        const float motion = (distance - presentation.offset) / seconds;
        const float weight = std::min(1.0F, seconds / kSpeedWindow);
        presentation.drag(distance, presentation.speed + (motion - presentation.speed) * weight);
        return;
    }

    if (presentation.dragging) {
        requests.released = presentation.weak_from_this();
    }
}

// A press outside the surface, or outside the root of a screen that draws its own card, dismisses a modal presentation in the next update, while a press that a control under the pointer takes never reaches the backdrop.
void PresentationView::followBackdrop(Presentation& presentation, const math::Rect2D& surface, const Navigation::Look& look) {
    const std::optional<PointerState::Press>& press = presentation.backdropRegion->getState().getPress();
    if (!presentation.isModal() || !presentation.isDismissible() || look.inert || !press || !press->began) {
        return;
    }

    const std::shared_ptr<Gui>& gui = presentation.getScreen()->getGui();
    const math::Rect2D kept = surface.isEmpty() && gui ? gui->getRoot().getBounds() : surface;
    if (!kept.contains(press->start)) {
        requests.tapped = presentation.weak_from_this();
    }
}

float PresentationView::getBehindScale(const Presentation& presentation, const Navigation::Look& look) const {
    if (!presentation.lastFrame) {
        return 1.0F;
    }

    const float scale = presentation.getLayout(*presentation.lastFrame).behindScale;
    return 1.0F - (1.0F - scale) * (1.0F - look.distance);
}

PresentationView::Requests PresentationView::takeRequests() noexcept {
    return std::exchange(requests, {});
}

} // namespace haylen::ui
