#include "ui/PresentationView.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <optional>
#include <utility>

#include "haylen/2d/graphics/Box2D.hpp"
#include "haylen/2d/graphics/Glass2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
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
#include "haylen/ui/style/StyleKey.hpp"
#include "ui/ScrollArbiter.hpp"

namespace haylen::ui {

PresentationView::PresentationView(Backend& drawing, Context& drawingContext, GuiLayer& pointerLayer) : backend(drawing), context(drawingContext), layer(pointerLayer) {}

// The anchor of a popover counts only while its node drew in this frame or the last one, so a popover whose control went away floats in the middle.
PresentationStyle::Frame PresentationView::prepare(Presentation& presentation, Gui& gui) {
    PresentationStyle::Frame frame{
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
Transform PresentationView::getPose(const PresentationStyle::Layout& layout, const Navigation::Look& look) const {
    const math::Rect2D display = backend.getDisplayRect();
    const float width = layout.surface.isEmpty() ? layout.area.width : layout.surface.width;
    const float top = layout.surface.isEmpty() ? layout.area.y : std::min(layout.area.y, layout.surface.y);
    return look.pose(width, display.getBottom() - top, context.isRightToLeft());
}

void PresentationView::drawChrome(Presentation& presentation, const PresentationStyle::Layout& layout, const Navigation::Look& look, const Transform& pose, bool interactive) {
    const float shown = 1.0F - look.distance;
    const math::Vec2 offset = pose.offset;
    // The chrome moves and fades with the screen every frame, so it records into lists of the frame that play under the screen, the surface posed around its center as the screen is.
    if (presentation.isModal() && layout.backdrop) {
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

    const bool sideways = layout.drag == PresentationStyle::Drag::Start;
    const bool movable = !look.inert && layout.drag != PresentationStyle::Drag::None && (presentation.getOptions().detents.size() > 1 || presentation.isDismissible());
    presentation.surfaceRegion->setInterest(movable ? GestureInterest{.pansHorizontally = sideways, .pansVertically = !sideways} : GestureInterest{});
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

// The grabber cycles the detents on a tap, a drag of the surface or the grabber moves the presentation and a tap on the backdrop dismisses it.
void PresentationView::followRegions(Presentation& presentation, const PresentationStyle::Layout& layout, const Navigation::Look& look, math::Vec2 offset, const math::Rect2D& surface, std::optional<Panes::Id> pane) {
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
        tree.addButton(context, item, reach, context.getText(EngineTexts::Id::SheetGrabber));
        const bool pressed = clicked || tree.takePress(item);
        if (pressed && !presentation.dragging) {
            requests.cycled = presentation.weak_from_this();
        }
    }

    followDrag(presentation, layout.drag, surface);
    followBackdrop(presentation, layout.surface.isEmpty() ? layout.surface : surface, look);
}

void PresentationView::paintBackdrop(Painter& painter, float shown) {
    const math::Rect2D display = backend.getLiftedDisplayRect();
    const math::Color dim = context.getColor(Theme::Color::Overlay);
    painter.drawShape({.bounds = display, .color = dim.withAlpha(dim.a * shown)});
}

// The surface moves with its screen, a floating card or popover casts the shadow of the theme, and a sheet shows its grabber in the band along its top.
void PresentationView::paintSurface(Painter& painter, const Presentation& presentation, const PresentationStyle::Layout& layout, math::Vec2 offset) {
    if (layout.surface.isEmpty()) {
        return;
    }

    const Theme::Color role = layout.background ? Theme::Color::Background : Theme::Color::Panel;
    const Presentation::Options& options = presentation.getOptions();
    const bool covers = context.getConditions().has(StyleKey::Condition::ReducedTransparency);
    const float opacity = covers ? 1.0F : options.opacity.value_or(std::clamp(context.getMetric(Theme::Metric::OverlayOpacity), 0.0F, 1.0F));
    const math::Color base = options.color.value_or(context.getColor(role));
    const math::Color color = base.withAlpha(base.a * opacity);
    const float blur = covers || color.a >= 1.0F ? 0.0F : options.blur.value_or(context.getMetric(Theme::Metric::OverlayBlur));
    const math::Rect2D surface = layout.surface.translated(offset);
    const bool translucent = blur > 0.0F || opacity < 1.0F;
    if (blur > 0.0F) {
        painter.drawGlass({.bounds = surface, .radii = layout.radii}, {.blur = blur});
    }

    if (layout.shadow && translucent) {
        paintOuterShadow(painter, surface, layout.radii);
    } else if (layout.shadow) {
        Surfaces::drawShadow(painter, context, surface, layout.radii[0]);
    }

    painter.drawShape({.bounds = surface, .radii = layout.radii, .color = color});
    if (layout.arrow) {
        PresentationStyle::Layout moved = layout;
        moved.arrow = *layout.arrow + offset;
        paintArrow(painter, moved, color, blur, translucent);
    }

    if (!layout.grabber.isEmpty()) {
        const math::Color ink = context.getColor(Theme::Color::TextMuted);
        const math::Rect2D grabber = layout.grabber.translated(offset);
        Surfaces::fill(painter, grabber, ink.withAlpha(ink.a * 0.5F), grabber.height * 0.5F);
    }
}

// A surface that shows what lies behind it casts the shadow of the theme only outside its edge, where a shadow under it would darken what shows through.
void PresentationView::paintOuterShadow(Painter& painter, const math::Rect2D& surface, const std::array<float, 4>& radii) {
    graphics2d::Box2D box;
    for (std::size_t index = 0; index < radii.size(); ++index) {
        box.corners[index].radius = {radii[index], radii[index]};
    }

    box.shadows.push_back({.offset = {0.0F, context.getMetric(Theme::Metric::ShadowOffset)}, .blur = context.getMetric(Theme::Metric::ShadowSize), .color = context.getColor(Theme::Color::Shadow)});
    painter.drawBox(surface, box);
}

// The arrow is a triangle from the edge of the popover to the middle of its anchor, overlapping the surface by a unit so no seam shows between them, while a translucent one ends at the edge, since the colors of the two would add up where they overlap. Its sides meet at a right angle at the tip, so it is the half of a square turned by 45 degrees that the clip keeps between the tip and the base.
void PresentationView::paintArrow(Painter& painter, const PresentationStyle::Layout& layout, math::Color color, float blur, bool translucent) {
    const math::Vec2 tip = *layout.arrow;
    const float reach = Presentation::kArrowSize + (translucent ? 0.0F : 1.0F);
    const float toward = layout.arrowUp ? 1.0F : -1.0F;
    const math::Vec2 base{tip.x, tip.y + toward * reach};
    const float side = reach * std::numbers::sqrt2_v<float>;
    painter.pushClip(math::Rect2D::fromMinMax({tip.x - reach, std::min(tip.y, base.y)}, {tip.x + reach, std::max(tip.y, base.y)}));
    const graphics2d::Shape2D shape{.bounds = math::Rect2D::fromCenter(base, {side, side}), .rotation = std::numbers::pi_v<float> * 0.25F, .color = color};
    if (blur > 0.0F) {
        painter.drawGlass(shape, {.blur = blur});
    }

    painter.drawShape(shape);
    painter.popClip();
}

float PresentationView::getDragDistance(PresentationStyle::Drag drag, math::Vec2 dragged) const {
    if (drag != PresentationStyle::Drag::Start) {
        return dragged.y;
    }

    return context.isRightToLeft() ? dragged.x : -dragged.x;
}

// The gesture arena gives a press on the surface or the grabber to the drag once it travels past the slop along the axis the surface closes on, and the drag moves the surface from where it showed. The drag ends when the press lets go, which the next update settles with the speed of the pointer, and a press that the system cancelled lets the surface glide back.
void PresentationView::followDrag(Presentation& presentation, PresentationStyle::Drag drag, const math::Rect2D& surface) {
    for (const std::shared_ptr<PointerRegion>& region : {presentation.surfaceRegion, presentation.grabberRegion}) {
        const std::optional<PointerState::Press>& press = region->getState().getPress();
        const bool pans = press && (press->won == GestureArena::Gesture::PanVertical || press->won == GestureArena::Gesture::PanHorizontal);
        if (pans && !press->isHeld() && !press->cancelled && presentation.dragging) {
            presentation.drag(presentation.dragStart + getDragDistance(drag, press->position - press->origin));
            requests.released = presentation.weak_from_this();
            requests.speed = getDragDistance(drag, press->flick.value_or(backend.getPointer().getVelocity()));
            return;
        }

        if (!pans || !press->isHeld()) {
            continue;
        }

        if (!presentation.dragging) {
            presentation.dragStart = presentation.offset;
        }

        presentation.drag(presentation.dragStart + getDragDistance(drag, press->position - press->origin));
        return;
    }

    if (followContent(presentation, surface) || !presentation.dragging) {
        return;
    }

    if (!backend.getPointer().hasLifted()) {
        presentation.dragging = false;
        return;
    }

    // Content that flings on takes the speed of the finger, and the sheet around it settles without one.
    const ItemStack::Id id = context.getId(&presentation);
    const ScrollArbiter& arbiter = backend.getScrollArbiter();
    requests.released = presentation.weak_from_this();
    requests.speed = arbiter.isDragging(id) ? static_cast<float>(arbiter.takeRelease(id, ScrollPhysics::Clamp).velocity) : getDragDistance(drag, backend.getPointer().getVelocity());
}

bool PresentationView::followContent(Presentation& presentation, const math::Rect2D& surface) {
    const std::optional<float> above = presentation.getRoomAbove();
    ScrollArbiter& arbiter = backend.getScrollArbiter();
    const ScrollArbiter::Press& press = arbiter.getPress();
    if (!above || (!press.down && !press.lifted)) {
        return false;
    }

    const ItemStack::Id id = context.getId(&presentation);
    const ScrollArbiter::DragRoom room = ScrollArbiter::DragRoom::along(-static_cast<double>(*above), 0.0, false, true);
    if (!arbiter.joinDrag(id, surface, false, room)) {
        return false;
    }

    const auto share = static_cast<float>(arbiter.takeDragShare(id, room).distance);
    if (share != 0.0F || presentation.dragging) {
        presentation.drag(presentation.offset + share);
    }

    return press.down;
}

// A tap outside the surface, or outside the root of a screen that draws its own card, dismisses a modal presentation in the next update, while a finger that lands there and travels dismisses nothing, and a press that a control under the pointer takes never reaches the backdrop.
void PresentationView::followBackdrop(Presentation& presentation, const math::Rect2D& surface, const Navigation::Look& look) {
    const std::optional<PointerState::Press>& press = presentation.backdropRegion->getState().getPress();
    if (!presentation.isModal() || !presentation.isDismissible() || look.inert || !press || !press->tapped || press->over != PointerRegion::kWhole) {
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
