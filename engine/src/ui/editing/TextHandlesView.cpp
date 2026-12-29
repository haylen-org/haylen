#include "ui/editing/TextHandlesView.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>

#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/Transform.hpp"
#include "haylen/ui/input/PointerRegion.hpp"
#include "haylen/ui/layers/GuiLayer.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "haylen/ui/paint/Panes.hpp"
#include "ui/editing/LoupeSource.hpp"
#include "ui/editing/TextSession.hpp"

namespace haylen::ui {

TextHandlesView::TextHandlesView(Context& drawingContext, GuiLayer& pointerLayer, TextSession& textSession, platform::SystemInfo::Os system) : context(drawingContext), layer(pointerLayer), session(textSession) {
    session.getHandles().setStyle(findStyle(system));
    for (std::shared_ptr<PointerRegion>& region : regions) {
        region = std::make_shared<PointerRegion>();
        region->setInterest({.claim = true});
    }
}

TextHandles::Style TextHandlesView::findStyle(platform::SystemInfo::Os system) noexcept {
    using Os = platform::SystemInfo::Os;
    const bool apple = system == Os::Ios || system == Os::IpadOs || system == Os::TvOs || system == Os::VisionOs || system == Os::MacOs;
    return apple ? TextHandles::Style::Apple : TextHandles::Style::Standard;
}

// Each handle draws in a pane of its own right over the pane of the field, so a popup over the field covers the handles as it covers the field, and the handles of a field in a window, a sheet or a popup lie over it. The pane takes the pointer in the press area of its handle alone, while its paint may cross that area.
void TextHandlesView::draw(const math::Rect2D& screen) {
    TextHandles& handles = session.getHandles();
    if (session.getLoupeSource() == nullptr || handles.getShapes().empty()) {
        return;
    }

    const math::Rect2D display = context.getBackend().getDisplayRect();
    for (const TextHandles::Shape& shape : handles.getShapes()) {
        context.beginPane({.id = Panes::makeId("textHandle", static_cast<std::uint64_t>(shape.handle)), .area = shape.area, .clip = display, .over = session.getFieldPane()});
        DrawList& parts = context.getFrameDrawList();
        Painter painter(parts);
        PointerRegion& region = *regions[static_cast<std::size_t>(shape.handle)];
        layer.showRegion(regions[static_cast<std::size_t>(shape.handle)], shape.area, context.getPointerPane());
        follow(shape.handle, region);
        paintHandle(painter, shape);
        context.play(parts);
        context.endPane();
    }

    if (const std::optional<TextHandles::Loupe> loupe = handles.getLoupe(screen)) {
        context.requestFrame();
        drawLoupe(*loupe);
    }
}

// A finger that presses a handle drags it until it lifts, and the field moves the end of the handle in its next frame.
void TextHandlesView::follow(TextHandles::Handle handle, PointerRegion& region) {
    TextHandles& handles = session.getHandles();
    const std::optional<PointerState::Press>& press = region.getState().getPress();
    if (press && press->isHeld()) {
        if (press->began || handles.getDragged() != handle) {
            handles.press(handle, press->began ? press->start : press->position);
        }

        handles.drag(press->position);

        context.requestFrame();
    } else if (handles.getDragged() == handle) {
        handles.letGo();
        context.requestFrame();
    }

    region.getState().settle();
}

// An Apple handle is a line along its end with a round knob, and a standard handle is a drop whose point touches its end: the corner of a square of rounded corners, turned up for the caret.
void TextHandlesView::paintHandle(Painter& painter, const TextHandles::Shape& shape) const {
    const math::Color color = context.getColor(Theme::Color::Caret);
    const float radius = shape.radius;
    if (session.getHandles().getStyle() == TextHandles::Style::Apple) {
        painter.drawShape({.bounds = shape.stem, .color = color});
        painter.drawShape({.kind = graphics2d::Shape2D::Kind::Ellipse, .bounds = {shape.center.x - radius, shape.center.y - radius, radius * 2.0F, radius * 2.0F}, .color = color});
        return;
    }

    const math::Rect2D square{shape.center.x - radius, shape.center.y - radius, radius * 2.0F, radius * 2.0F};
    if (shape.handle == TextHandles::Handle::Caret) {
        painter.drawShape({.bounds = square, .radii = {0.0F, radius, radius, radius}, .rotation = std::numbers::pi_v<float> * 0.25F, .color = color});
        return;
    }

    const bool start = shape.handle == TextHandles::Handle::Start;
    const std::array<float, 4> radii = start ? std::array{radius, 0.0F, radius, radius} : std::array{0.0F, radius, radius, radius};
    painter.drawShape({.bounds = square, .radii = radii, .color = color});
}

// The loupe shows the field as it draws, magnified around the point it names, clipped to its frame between its shadow and its border. The field draws in its own coordinates, which the loupe maps so the point lands in its middle.
void TextHandlesView::drawLoupe(const TextHandles::Loupe& loupe) {
    const LoupeSource& source = *session.getLoupeSource();
    const math::Rect2D& frame = loupe.frame;
    context.beginPane({.id = Panes::makeId("textLoupe"), .area = context.getBackend().getDisplayRect(), .input = false, .over = session.getFieldPane()});

    DrawList& under = context.getFrameDrawList();
    Painter back(under);
    Surfaces::drawShadow(back, context, frame, loupe.radius, kShadowLift);
    back.drawShape({.bounds = frame, .radii = {loupe.radius, loupe.radius, loupe.radius, loupe.radius}, .color = context.getColor(Theme::Color::Raised)});
    context.play(under);

    const float zoom = loupe.zoom;
    const math::Vec2 shift = (source.getLoupeOffset() - loupe.focus) * zoom + frame.getCenter();
    const math::Rect2D clip = math::Rect2D::fromMinMax((frame.getMin() - shift) / zoom, (frame.getMax() - shift) / zoom);
    DrawList& magnified = context.getFrameDrawList();
    Painter field(magnified);
    field.pushClip(clip, loupe.radius / zoom);
    source.paintLoupe(field, context);
    field.popClip();
    context.pushReshape({.scale = {zoom, zoom}}, {}, shift);
    context.play(magnified);
    context.popReshape();

    DrawList& over = context.getFrameDrawList();
    Painter edge(over);
    edge.drawOutline(frame, loupe.radius, context.getMetric(Theme::Metric::BorderWidth), context.getColor(Theme::Color::Border));
    context.play(over);
    context.endPane();
}

} // namespace haylen::ui
