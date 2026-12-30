#include "ui/Popup.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <vector>

#include "haylen/math/Insets.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/InteractionState.hpp"
#include "haylen/ui/OverlayCollector.hpp"
#include "haylen/ui/PopupPlacement.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/Transform.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/motion/Transition.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "haylen/ui/style/ComponentStyle.hpp"
#include "haylen/ui/style/Corners.hpp"
#include "haylen/ui/style/Paint.hpp"
#include "haylen/ui/style/PartStyle.hpp"
#include "haylen/ui/style/ResolvedStyle.hpp"
#include "haylen/ui/style/Shadow.hpp"
#include "haylen/ui/style/StyleBlock.hpp"
#include "haylen/ui/style/StyleKey.hpp"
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

// The popup keeps the frame it closed in while it leaves, so a control that moves meanwhile never carries a popup that fades away.
std::optional<math::Rect2D> Popup::begin(Context& context, float contentPadding, math::Vec2 content, const math::Rect2D& anchor, float minimumWidth) {
    key = getKey(context);
    FocusNavigator& focus = context.getFocus();
    Component& node = *context.getDrawingNode();

    // A control that the app disables lets its popup go, which would otherwise keep every press from the rest of the UI and take none itself.
    if (context.isDisabled()) {
        close(context);
    }

    if (!follow(context, node, focus.getOverlays().isOpen(key))) {
        return std::nullopt;
    }

    // The popup is as tall as its content up to the room on its side of the anchor, and the content of a taller one scrolls, which is known before the popup draws, so its size never changes back and forth.
    if (!leaving) {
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
    }

    context.beginPane({.id = Panes::makeId("overlay", key), .area = frame, .clip = std::nullopt, .inert = leaving, .stack = Panes::Stack::Front});
    if (leaving) {
        targetsSuspended = focus.areTargetsSuspended();
        focus.suspendTargets(true);
        context.getAccessibility().beginHidden();
    } else {
        focus.getOverlays().cover(key, frame, context.getPointerPane());
        focus.beginOverlay(key);
        context.getAccessibility().beginPopup();
    }

    beginLook(context, node, anchor);
    DrawList& list = context.getFrameDrawList();
    Painter painter(list);
    Surfaces::drawFloatingBox(painter, context, frame, node.getPartStyle(kPart));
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
    if (overflowing && !leaving) {
        const double reach = std::max(0.0F, box.height + padding * 2.0F - frame.height);
        const Component* node = context.getDrawingNode();
        const std::optional<math::Vec2> pointer = context.getBackend().getPointer().getPosition();
        const bool overNode = node != nullptr && node->getPointerState().isOver() && pointer && frame.contains(*pointer);
        const bool overPane = pointer && context.getBackend().findPointerPane(*pointer) == context.getPointerPane();
        const bool hovered = overNode || overPane;
        const double offset = scroll.update(context, key, frame, reach, frame.height, hovered, std::nullopt);
        if (const std::optional<double> revealed = context.getFocus().revealIn(firstTarget, frame.inset(math::Insets::uniform(padding)), false, offset, reach, ScrollFade::getLength(context, frame, false))) {
            scroll.jumpTo(*revealed);
        }

        scroll.addFocus(context, key, frame, firstTarget);
    }

    endLook(context);
    if (leaving) {
        context.getAccessibility().endHidden();
        context.getFocus().suspendTargets(targetsSuspended);
    } else {
        context.getAccessibility().endPopup();
        context.getFocus().endOverlay();
    }

    context.endPane();
}

// An open popup holds the state `expanded` of its node. A popup that closes draws on in the frame it closed, whose node still shows its open look, and then while the style of its node moves to its closed look.
bool Popup::follow(Context& context, Component& node, bool open) {
    node.followPopup(context, open);
    if (open) {
        appearing = !shown;
        shown = true;
        leaving = false;
        node.addInteraction(InteractionState::State::Expanded);
        return true;
    }

    // Only a part whose transitions move its opacity or its transform leaves, so a popup without them goes at once.
    const ResolvedStyle& style = node.getStyle();
    const ResolvedStyle::Part& part = node.getPartStyle(kPart);
    const bool moves = style.findTransition(part, Transition::Property::Opacity) != nullptr || style.findTransition(part, Transition::Property::Transform) != nullptr;
    appearing = false;
    leaving = moves && (shown || (leaving && node.isStyleMoving()));
    shown = false;
    if (leaving) {
        context.requestFrame();
    }

    return leaving;
}

// The part moves and scales the popup around the middle of its edge next to the anchor, so the popup grows out of the control that opened it.
void Popup::beginLook(Context& context, const Component& node, const math::Rect2D& anchor) {
    const ResolvedStyle::Part& part = node.getPartStyle(kPart);
    const Transform look{.scale = part.scale, .opacity = part.opacity, .tint = part.tint};
    reshaped = look.isReshaping() || part.translate != math::Vec2{};
    if (!reshaped) {
        return;
    }

    const bool below = frame.getCenter().y >= anchor.getCenter().y;
    const math::Vec2 center{frame.getCenter().x, below ? frame.y : frame.y + frame.height};
    context.pushReshape(look, center, part.translate);
}

void Popup::endLook(Context& context) {
    if (reshaped) {
        context.popReshape();
    }
}

void Popup::writeDefaultStyle(Context& context, ComponentStyle& style) {
    writeDefaultSurface(context, style);
    PartStyle& part = style.getPart(kPart);
    StyleBlock& closed = part.getBase();
    closed.effects.opacity = 0.0F;
    closed.effects.scale = math::Vec2{kClosedScale, kClosedScale};
    Transition motion;
    motion.durationToken = Theme::Duration::Short;
    motion.easeToken = Theme::Easing::Decelerate;
    closed.motion.transitions[static_cast<std::size_t>(Transition::Property::Opacity)] = motion;
    closed.motion.transitions[static_cast<std::size_t>(Transition::Property::Transform)] = motion;

    StyleBlock& open = part.getBlock(StyleKey::of(InteractionState::State::Expanded));
    open.effects.opacity = 1.0F;
    open.effects.scale = math::Vec2{1.0F, 1.0F};
}

void Popup::writeDefaultSurface(Context& context, ComponentStyle& style) {
    BoxStyle& box = style.getPart(kPart).getBase().box;
    box.background = std::vector<Paint>{Paint(Theme::Color::Raised), Paint(Theme::Surface::Menu)};
    if (!context.getConditions().has(StyleKey::Condition::ReducedTransparency)) {
        writeTranslucency(context, style);
    }

    box.border.setAll({.width = context.getMetric(Theme::Metric::BorderWidth), .color = Paint(Theme::Color::Border)});
    box.radius = Corners::all(context.getMetric(Theme::Metric::PanelRadius));
    box.shadows = std::vector<Shadow>{{.y = context.getMetric(Theme::Metric::ShadowOffset), .blur = context.getMetric(Theme::Metric::ShadowSize)}};
}

// The metrics of the theme for what floats blur what lies behind the popup and thin its color, whose shadow falls only outside its box.
void Popup::writeTranslucency(Context& context, ComponentStyle& style) {
    const math::Color raised = context.getColor(Theme::Color::Raised);
    const math::Color color = raised.withAlpha(raised.a * std::clamp(context.getMetric(Theme::Metric::OverlayOpacity), 0.0F, 1.0F));
    if (color.a >= 1.0F) {
        return;
    }

    StyleBlock& base = style.getPart(kPart).getBase();
    base.box.background = std::vector<Paint>{Paint(color), Paint(Theme::Surface::Menu)};
    if (const float blur = context.getMetric(Theme::Metric::OverlayBlur); blur > 0.0F) {
        base.effects.backdrop = Effects::Backdrop{.glass = graphics2d::Glass2D{.blur = blur}};
    }
}

} // namespace haylen::ui
