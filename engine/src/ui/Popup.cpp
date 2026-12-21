#include "ui/Popup.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

#include <imgui_internal.h>

#include "haylen/math/Insets.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/OverlayCollector.hpp"
#include "haylen/ui/PopupPlacement.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/ScrollFade.hpp"

namespace haylen::ui {

TargetId Popup::getKey(const Context& context) const {
    return context.getId(name);
}

void Popup::open(Context& context) {
    FocusNavigator& focus = context.getFocus();
    focus.getOverlays().open(getKey(context), focus.getFocusedTarget());
    shown = false;
}

void Popup::close(Context& context) {
    static_cast<void>(context.getFocus().getOverlays().close(getKey(context)));
}

bool Popup::isOpen(Context& context) const {
    return context.getFocus().getOverlays().isOpen(getKey(context));
}

std::optional<math::Rect2D> Popup::begin(Context& context, float contentPadding, math::Vec2 content, const math::Rect2D& anchor, float minimumWidth) {
    key = getKey(context);
    FocusNavigator& focus = context.getFocus();
    if (!focus.getOverlays().isOpen(key)) {
        shown = false;
        return std::nullopt;
    }

    appearing = !shown;
    shown = true;

    // The popup is as tall as its content up to the room on its side of the anchor, and the content of a taller one scrolls, which is known before the popup draws, so its size never changes back and forth.
    padding = contentPadding;
    const math::Vec2 needed{std::max({minimumWidth, anchor.width, std::ceil(content.x) + padding * 2.0F}), content.y + padding * 2.0F};
    const PopupPlacement::Request request{
        .anchor = anchor,
        .size = needed,
        .area = context.getBackend().getPopupArea(),
        .side = PopupPlacement::Side::Bottom,
        .align = context.isRightToLeft() ? PopupPlacement::Align::End : PopupPlacement::Align::Start,
        .gap = kAnchorGap,
    };
    frame = PopupPlacement::place(request).frame;
    overflowing = needed.y > frame.height;

    context.beginPane({.id = Panes::makeId("overlay", key), .area = frame, .stack = Panes::Stack::Front});
    focus.getOverlays().cover(key, frame, context.getPointerPane());
    focus.beginOverlay(key);

    const float radius = context.getMetric(Theme::Metric::PanelRadius);
    DrawList& list = context.getFrameDrawList();
    Painter painter(list);
    Surfaces::drawShadow(painter, context, frame, radius);
    Surfaces::draw(painter, context, Theme::Surface::Menu, frame, context.getColor(Theme::Color::Raised), context.getColor(Theme::Color::Border), radius);
    context.play(list);

    // The content draws moved by the offset of the popup inside its frame, and fades out along the edges of the frame where more of it continues, as the content of the other areas that scroll does.
    const double offset = overflowing ? std::clamp(scroll.getOffset(), 0.0, scroll.getMaximum()) : 0.0;
    const LayoutContext layout(context);
    box = {frame.x + padding, frame.y + padding - layout.roundY(static_cast<float>(offset)), content.x, content.y};
    firstTarget = focus.getTargetCount();
    context.pushClip(frame);
    faded = overflowing && ScrollFade::begin(context, frame.inset(Surfaces::getFrame(context, Theme::Surface::Menu)), false, offset, scroll.getMaximum() - offset);
    return box;
}

// The popup takes the wheel and the finger while the pointer lies over its frame, where the node that draws it says so or where the pointer finds its pane, such as over the padding around the content, and the focus that lands on a control in it brings the control into view.
void Popup::end(Context& context) {
    if (faded) {
        ScrollFade::end(context);
    }

    context.popClip();
    if (overflowing) {
        const double reach = std::max(0.0F, box.height + padding * 2.0F - frame.height);
        const Component* node = context.getDrawingNode();
        const std::optional<math::Vec2> pointer = context.getBackend().getPointer().getPosition();
        const bool overNode = node != nullptr && node->getPointerState().isOver() && pointer && frame.contains(*pointer);
        const bool overPane = pointer && context.getBackend().findPointerPane(*pointer) == context.getPointerPane();
        const bool hovered = overNode || overPane;
        const double offset = scroll.update(context, key, frame, reach, frame.height, hovered, std::nullopt);
        if (const std::optional<double> revealed = context.getFocus().revealIn(firstTarget, frame.inset(math::Insets::uniform(padding)), false, offset, reach)) {
            scroll.jumpTo(*revealed);
        }
    }

    context.getFocus().endOverlay();
    context.endPane();
}

} // namespace haylen::ui
