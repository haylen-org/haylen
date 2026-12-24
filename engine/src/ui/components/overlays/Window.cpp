#include "ui/components/overlays/Window.hpp"

#include <algorithm>
#include <array>
#include <utility>

#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/EngineTexts.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/PaintLayer.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "haylen/ui/paint/Panes.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void Window::describe(KindBuilder<Window>& builder) {
    const Invalidation measured = Invalidation::kLayout | Invalidation::kAccessibility;
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    builder.name("Window").parts({"surface", "titleBar", "title", "close"}).event<Moved>().event<Closed>();
    describeLinear(builder);
    builder.property<&Window::title>("title", {.invalidation = measured});
    builder.property<&Window::open>("open", {.invalidation = measured, .flags = inspected});
    builder.property<&Window::closable>("closable", {.invalidation = Invalidation::kLayout, .flags = inspected});
    builder.property<&Window::movable>("movable", {.invalidation = Invalidation::kNone, .flags = inspected});
    builder.property<&Window::requestedX>("x", {.invalidation = Invalidation::kLayout, .flags = {.inspect = true}});
    builder.property<&Window::requestedY>("y", {.invalidation = Invalidation::kLayout, .flags = {.inspect = true}});
}

void Window::completeProperties(const PropertyReader& reader) {
    Linear::completeProperties(reader);

    const bool movedX = reader.has("x");
    const bool movedY = reader.has("y");
    if (!movedX && !movedY) {
        return;
    }

    // A coordinate given alone keeps the other one where the window is.
    if (designPosition) {
        if (!movedX) {
            requestedX = designPosition->x;
        }

        if (!movedY) {
            requestedY = designPosition->y;
        }
    }
}

math::Insets Window::getPadding(Context& context) const {
    const math::Insets own = Linear::getPadding(context);
    const math::Insets image = Surfaces::getPadding(context, Theme::Surface::Window);
    const float panel = own == math::Insets{} ? context.getMetric(Theme::Metric::PanelPadding) : 0.0F;
    return {own.left + image.left + panel, own.top + panel, own.right + image.right + panel, own.bottom + image.bottom + panel};
}

math::Vec2 Window::measureContent(LayoutContext&, const Constraints&) {
    return {};
}

// A window places itself and its children while it renders, so the pass of its parent only keeps whether it was forced, and a pass ahead of the frame places a window that drew in the last one.
void Window::arrangeContent(LayoutContext& layout, const math::Rect2D&) {
    if (!layout.isAhead() || !open || rank == 0) {
        forcedLayout = forcedLayout || layout.isForced();
        return;
    }

    Linear::arrangeContent(layout, getContent(layout.getContext(), place(layout)).translated(-drawnShift));
}

math::Vec2 Window::getSize(LayoutContext& layout) {
    Context& context = layout.getContext();
    const math::Rect2D safe = context.getBackend().getSafeRect();
    const float header = context.getMetric(Theme::Metric::WindowTitleHeight);
    const float width = std::min(getCommon().width.value_or(Linear::measureContent(layout, Constraints::forWidth(safe.width)).x), safe.width);
    const float height = std::min(getCommon().height.value_or(header + Linear::measureContent(layout, Constraints::forWidth(width)).y), safe.height);
    return {width, height};
}

// The window lies where the pointer drags it, where the app asked or the person let go of it, or in the middle of the safe area, and inside the safe area at every scale of the UI, but for the part of its body below the title bar that may leave the bottom.
// A window in the middle keeps the point it took there until the safe area changes, so content that grows, such as a section that opens, grows down and never moves away from the pointer that pressed it.
math::Rect2D Window::place(LayoutContext& layout) {
    Context& context = layout.getContext();
    const math::Vec2 size = getSize(layout);
    const math::Rect2D safe = context.getBackend().getSafeRect();
    const float header = context.getMetric(Theme::Metric::WindowTitleHeight);
    if (centeredIn != safe) {
        centeredIn = safe;
        centered = safe.getCenter() - size * 0.5F;
    }

    const math::Vec2 requested = context.toUi({requestedX.value_or(0.0F), requestedY.value_or(0.0F)});
    const math::Vec2 start = dragged.value_or(math::Vec2{requestedX ? requested.x : centered.x, requestedY ? requested.y : centered.y});
    position = {std::clamp(start.x, safe.x, std::max(safe.x, safe.getRight() - size.x)), std::clamp(start.y, safe.y, std::max(safe.y, safe.getBottom() - header))};
    designPosition = context.toDesign(position);
    const math::Rect2D frame{position.x, position.y - context.getBackend().getKeyboardOffset(), size.x, size.y};
    setBounds(frame, {position.x, position.y, size.x, size.y});
    return frame;
}

math::Rect2D Window::getContent(Context& context, const math::Rect2D& frame) {
    const float header = context.getMetric(Theme::Metric::WindowTitleHeight);
    return {frame.x, frame.y + header, frame.width, std::max(0.0F, frame.height - header)};
}

void Window::render(Context& context, const math::Rect2D&) {
    if (!open) {
        rank = 0;
        dragged.reset();
        centeredIn.reset();
        return;
    }

    LayoutContext layout(context, std::exchange(forcedLayout, false) ? LayoutContext::Pass::Whole : LayoutContext::Pass::Changes);
    const math::Rect2D frame = place(layout);

    // The window floats in a pane of its own over the GUIs, which a press on it or the focus that moves into it brings to the front of the other windows, as on a window of the system, and a window comes to the front as it opens.
    const Panes::Id pane = Panes::makeId("window", context.getId("##window"));
    const bool focused = context.getFocus().getFocusedPane() == pane;
    const bool pressed = getPointerState().isOver() && context.getBackend().getPointer().hasAnyBegun();
    if (rank == 0 || pressed || (focused && !focusedBefore)) {
        rank = context.getBackend().takePaneRank();
    }

    focusedBefore = focused;
    context.beginPane({.id = pane, .area = frame, .stack = Panes::Stack::Floating, .rank = rank});
    context.blockPointer(frame);
    context.getAccessibility().place(context, frame);

    // The paint of the window plays inside its own pane under its children, and what its painter places after them plays over them.
    playPaint(context, true);
    drawTitle(context, {frame.x, frame.y, frame.width, context.getMetric(Theme::Metric::WindowTitleHeight)});

    // The children lie in the coordinates of the layout, which the translation of the context moves to the screen as they draw.
    drawnShift = context.getTranslation();
    const math::Rect2D content = getContent(context, frame);
    Linear::arrangeContent(layout, content.translated(-drawnShift));
    drawClipped(context, content);

    if (open && closable && context.getFocus().answerCancel(pane)) {
        close(context);
    }

    playPaint(context, false);
    context.endPane();
}

// An image of the title bar caps the window, so the body starts behind the middle of the bar and no corner of it shows around the ends of the bar.
void Window::paint(PaintContext& paintContext, Painter& painter) {
    if (!open) {
        return;
    }

    Context& context = paintContext.getContext();
    const math::Rect2D& frame = paintContext.getBounds();
    const float header = context.getMetric(Theme::Metric::WindowTitleHeight);
    const float radius = context.getMetric(Theme::Metric::PanelRadius);
    const float cap = context.getSurface(Theme::Surface::TitleBar) != nullptr ? std::min(header * 0.5F, frame.height) : 0.0F;
    const math::Rect2D body{frame.x, frame.y + cap, frame.width, frame.height - cap};
    Surfaces::drawShadow(painter, context, frame, radius, kShadowLift);
    Surfaces::draw(painter, context, Theme::Surface::Window, body, context.getColor(Theme::Color::Panel), context.getColor(Theme::Color::Border), radius);
    paintTitle(painter, context, {frame.x, frame.y, frame.width, header});
}

// The close button follows the pointer over the bar, and a theme without an image of it gets a cross on a fill that shows under the pointer.
void Window::paintHighlight(PaintContext& paintContext, Painter& painter) {
    if (!open || !closable) {
        return;
    }

    Context& context = paintContext.getContext();
    const math::Rect2D& frame = paintContext.getBounds();
    const math::Rect2D cross = getCloseArea(context, {frame.x, frame.y, frame.width, context.getMetric(Theme::Metric::WindowTitleHeight)});
    if (Widgets::closeImage(painter, context, cross, closeState)) {
        return;
    }

    const bool hovering = closeState.has(InteractionState::State::Hovered);
    if (hovering) {
        Surfaces::fill(painter, cross, context.getColor(Theme::Color::Hover), context.getMetric(Theme::Metric::ControlRadius));
    }

    Widgets::cross(painter, cross.getCenter(), cross.width * 0.2F, context.getMetric(Theme::Metric::StrokeWidth), context.getColor(hovering ? Theme::Color::DangerText : Theme::Color::TextMuted));
}

// The close button stands at the end of the bar inside the padding of the image of the title bar, so it keeps clear of the rounded end of the bar.
math::Rect2D Window::getCloseArea(Context& context, const math::Rect2D& bar) const {
    const math::Rect2D inside = bar.inset(Surfaces::getPadding(context, Theme::Surface::TitleBar));
    const float side = closable ? inside.height : 0.0F;
    return context.mirror({inside.getRight() - side, inside.y, side, side}, bar).expanded(-side * 0.15F);
}

math::Rect2D Window::getGrip(Context& context, const math::Rect2D& bar) const {
    const math::Insets barPadding = Surfaces::getPadding(context, Theme::Surface::TitleBar);
    const float end = closable ? bar.inset(barPadding).height + barPadding.right : 0.0F;
    return context.mirror({bar.x, bar.y, bar.width - end, bar.height}, bar);
}

// An image of the title bar covers the whole bar, and the flat bar fills the top of the window inside its border, with its top corners parallel to the corners of the window. The close button, which follows the pointer, lies over the bar.
void Window::paintTitle(Painter& painter, Context& context, const math::Rect2D& bar) const {
    if (const Theme::Image* image = context.getSurface(Theme::Surface::TitleBar)) {
        Surfaces::drawNineSlice(painter, context, *image, bar, context.getColor(Theme::Color::Raised));
    } else {
        const float border = context.getMetric(Theme::Metric::BorderWidth);
        const math::Rect2D fill = math::Rect2D::fromMinMax({bar.x + border, bar.y + border}, {bar.getRight() - border, bar.getBottom()});
        const float top = Surfaces::getInnerRadius(context.getMetric(Theme::Metric::PanelRadius), border);
        Surfaces::fill(painter, fill, context.getColor(Theme::Color::Raised), std::array<float, 4>{top, top, 0.0F, 0.0F});
        Widgets::line(painter, {bar.x, bar.getBottom()}, {bar.getRight(), bar.getBottom()}, border, context.getColor(Theme::Color::Border));
    }

    const math::Rect2D text = getGrip(context, bar).inset(Surfaces::getPadding(context, Theme::Surface::TitleBar));
    const float inset = context.getMetric(Theme::Metric::ControlPaddingX);
    Typography::drawAligned(painter, context, Theme::Font::Button, {text.x + inset, text.y, std::max(0.0F, text.width - inset * 2.0F), text.height}, context.getColor(Theme::Color::Text), context.getText(title), Alignment::Start);
    painter.drawLayer(PaintLayer::Highlight);
}

void Window::drawTitle(Context& context, const math::Rect2D& bar) {
    if (closable) {
        const math::Rect2D area = getCloseArea(context, bar);
        const Widgets::Interaction state = Widgets::interact(context, area, context.getMetric(Theme::Metric::ControlRadius), "##close");
        closeState = state.state;
        context.getAccessibility().addPart(context, state.id, area, platform::AccessibilityElement::Role::Button, context.getText(EngineTexts::Id::Close), 0);
        if (state.clicked) {
            close(context);
        }
    }

    const math::Rect2D grip = getGrip(context, bar);
    if (!movable) {
        return;
    }

    // The title bar moves the window while the pointer holds it, and the new place is reported once it lets go.
    const Widgets::Interaction drag = Widgets::drag(context, grip, 0.0F, "##title", false);
    const std::optional<PointerState::Press>& press = getPointerState().getPress();
    if (drag.isPressed() && press) {
        if (!dragged) {
            grabbed = position - press->position;
        }

        dragged = press->position + grabbed;
        context.getBackend().setCursor(platform::Window::Cursor::ResizeAll);
    } else if (std::exchange(dragged, std::nullopt)) {
        // The place the person dragged the window to becomes the place it reads back as, so its properties put it there again.
        const math::Vec2 moved = context.toDesign(position);
        requestedX = moved.x;
        requestedY = moved.y;
        context.emit(*this, Moved{.x = moved.x, .y = moved.y});
    }
}

void Window::close(Context& context) {
    open = false;
    invalidatePaint();
    context.emit(*this, Closed{});
}

bool Window::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Dialog;
    element.label.assign(context.getText(title));
    return open;
}

} // namespace haylen::ui
