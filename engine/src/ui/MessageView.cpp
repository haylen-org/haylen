#include "ui/MessageView.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <optional>

#include "haylen/math/Insets.hpp"
#include "haylen/platform/Accessibility.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/MessageStack.hpp"
#include "haylen/ui/MessageStyle.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/Transform.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/input/GestureArena.hpp"
#include "haylen/ui/input/PointerRegion.hpp"
#include "haylen/ui/layers/GuiLayer.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "haylen/ui/paint/Panes.hpp"
#include "ui/MessageContent.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

MessageView::MessageView(Context& drawingContext, GuiLayer& pointerLayer, platform::Accessibility& screenReaders) : context(drawingContext), layer(pointerLayer), accessibility(screenReaders) {}

void MessageView::draw(const std::vector<std::shared_ptr<Message>>& messages, const math::Rect2D& area) {
    for (const std::shared_ptr<Message>& message : messages) {
        if (message->phase != Message::Phase::Gone) {
            drawMessage(*message, area);
        }
    }
}

// A message waits while the list of its stack is full, and its time runs from the frame it comes on screen, while nothing holds its stack. A message behind the front of a closed deck shrinks toward the edge and fades once more messages than the limit of the theme lie in front of it.
void MessageView::drawMessage(Message& message, const math::Rect2D& area) {
    MessageStack& stack = context.getMessages();
    if (message.key == 0) {
        message.key = stack.createKey();
    }

    if (message.since < 0.0) {
        message.since = context.getTime();
    }

    // A message grows with the text scale, within its area. The stacks of an edge that has no room for its start, middle and end stacks side by side form one stack, in which every message keeps its side, so they never cover each other.
    const Message::Content& content = *message.content;
    const float margin = context.getMetric(Theme::Metric::PanelPadding);
    const float widest = context.getMetric(Theme::Metric::ToastWidth) * context.getTextScale();
    const float width = std::max(0.0F, std::min(widest, area.width - margin * 2.0F));
    const MessageStyle& style = content.style;
    const bool deck = content.arrangement == MessageStack::Arrangement::Deck;
    const Layout layout = layOut(message, width, deck || style.fill);
    const bool bottom = MessageStack::isBottom(content.position);
    const bool shared = widest * 3.0F + margin * 4.0F > area.width;
    const MessageStack::Position stacked = shared ? (bottom ? MessageStack::Position::Bottom : MessageStack::Position::Top) : content.position;

    // A style shows its own limit at once, or the limit of the theme, as toasts do.
    const bool leaving = message.phase == Message::Phase::Leaving;
    const float spacing = context.getMetric(Theme::Metric::ItemSpacing);
    const float limit = context.getMetric(Theme::Metric::ToastLimit);
    const MessageStack::Request request{
        .key = message.key,
        .style = message.styleKey,
        .position = stacked,
        .arrangement = content.arrangement,
        .expandable = content.expandable,
        .extent = (layout.size.y + spacing) * (leaving ? message.appear : 1.0F),
        .since = message.since,
        .priority = message.priority,
        .shown = message.phase != Message::Phase::Waiting,
        .limit = style.limit > 0 ? style.limit : static_cast<std::size_t>(limit),
        .peek = context.getMetric(Theme::Metric::ToastPeek),
    };
    const std::optional<MessageStack::Placement> place = stack.place(request);
    if (!place) {
        if (leaving) {
            message.phase = Message::Phase::Gone;
        }

        return;
    }

    // A message behind the front of a closed deck peeks out past the far side of the front message, whatever their lengths, once it shrank by its depth.
    const bool reduced = accessibility.getSettings().reducedMotion;
    const float depth = static_cast<float>(place->depth);
    const float target = place->depth > 0 ? place->offset + place->front - spacing - layout.size.y * (1.0F - depth * kDeckShrink) : place->offset;
    const bool entered = message.phase == Message::Phase::Waiting;
    if (entered) {
        message.phase = Message::Phase::Shown;
        message.shownOnce = true;
        message.since = context.getTime();
        message.counted = message.since;
        message.offset = target;
        message.depth = depth;
        describe(message);

        if (!spoken.empty()) {
            accessibility.announce(spoken, message.priority == Message::Priority::High);
        }
    }

    // A message counts the time since the frame before, which an app that redraws on change skips until the message leaves, and nothing for the time that its stack was held then or is held now.
    const double now = context.getTime();
    const bool held = stack.isHeld(stacked);
    if (message.phase == Message::Phase::Shown && !held && !message.countedHeld) {
        message.elapsed += static_cast<float>(now - message.counted);
    }

    message.counted = now;
    message.countedHeld = held;

    const float duration = message.getDuration();
    if (message.phase == Message::Phase::Shown && duration > 0.0F && message.elapsed >= duration) {
        message.leave(Message::Reason::Timeout);
    }

    const bool going = message.phase == Message::Phase::Leaving;
    const float transition = context.getMetric(Theme::Metric::TransitionDuration);
    const float step = transition > 0.0F ? context.getDeltaSeconds() / transition : 1.0F;
    const float settle = reduced ? 1.0F : std::min(1.0F, step * 3.0F);
    const bool fresh = std::exchange(message.fresh, entered) || entered;
    const float move = fresh && transition > 0.0F ? 0.0F : step;
    message.appear = going ? std::max(0.0F, message.appear - move) : std::min(1.0F, message.appear + move);
    message.offset += (target - message.offset) * settle;
    message.depth += (depth - message.depth) * settle;
    if (going && message.appear <= 0.0F) {
        message.phase = Message::Phase::Gone;
        return;
    }

    // A message that comes in, leaves or moves to its place keeps the frames coming, and one that rests asks for the frame that ends its time.
    if (going || message.appear < 1.0F || std::fabs(target - message.offset) > kSettled || std::fabs(depth - message.depth) > kSettledDepth) {
        context.requestFrame();
    } else if (message.phase == Message::Phase::Shown && duration > 0.0F && !held) {
        context.requestFrameAfter(duration - message.elapsed);
    }

    // Start and end stacks line up with the sides of the area the UI starts and ends at. A message comes in from the edge of its stack, or travels its whole height when its style says so, as a banner drops in under the status bar.
    const MessageStack::Position position = content.position;
    const bool start = position == MessageStack::Position::TopStart || position == MessageStack::Position::BottomStart;
    const bool end = position == MessageStack::Position::TopEnd || position == MessageStack::Position::BottomEnd;
    float x = area.getCenter().x - layout.size.x * 0.5F;
    if (start || end) {
        x = (start != context.isRightToLeft()) ? area.x + margin : area.getRight() - margin - layout.size.x;
    }

    const float travel = reduced ? 0.0F : (style.travel == MessageStyle::Travel::Margin ? margin : layout.size.y + margin);
    const float slide = (1.0F - message.appear) * travel;
    const float y = bottom ? area.getBottom() - margin - message.offset - layout.size.y + slide : area.y + margin + message.offset - slide;
    const math::Vec2 density = context.getBackend().getDensity();
    const math::Rect2D frame{LayoutContext::roundTo(x + message.swipe, density.x), LayoutContext::roundTo(y, density.y), layout.size.x, layout.size.y};
    stack.cover(stacked, frame);

    const float scale = 1.0F - message.depth * kDeckShrink;
    const float fade = limit > 0.0F ? std::clamp(limit - message.depth, 0.0F, 1.0F) : 1.0F;
    const float alpha = message.appear * fade * (1.0F - std::min(1.0F, std::fabs(message.swipe) / std::max(1.0F, layout.size.x)));

    // Each message draws in a pane of its own, above every GUI and every presentation, with the messages behind the front of a deck under it. The messages behind the front of a deck that never opens leave every press to the front one. The edges of the message fade over a pixel that reaches past its frame, so its paint may cross the frame by a little.
    const Panes::Id pane = Panes::makeId("message", static_cast<std::uint64_t>(message.key));
    const bool input = fade >= 1.0F && !going && !(deck && !content.expandable && place->depth > 0);
    const math::Rect2D reach = frame.expanded(context.getMetric(Theme::Metric::BorderWidth) + 2.0F);
    context.beginPane({.id = pane, .area = frame, .clip = reach, .input = input, .stack = Panes::Stack::Front, .rank = kMessageRank - place->depth});
    context.pushId(static_cast<int>(pane));
    AccessibilityTree& tree = context.getAccessibility();
    if (tree.isEnabled()) {
        describe(message);
        tree.addElement(context, pane, frame, platform::AccessibilityElement::Role::Alert, spoken);
    }

    // A message behind the front of a deck draws at its full size and shrinks toward the edge of the stack, which the reshape that its parts play in does. The message moves, fades and follows its presses every frame, so its parts record into a list of the frame that plays in its reshape.
    const Transform look{.scale = {scale, scale}};
    const math::Vec2 anchor{frame.getCenter().x, bottom ? frame.getBottom() : frame.y};
    context.pushReshape(look, anchor);
    DrawList& parts = context.getFrameDrawList();
    Painter painter(parts);
    painter.pushOpacity(alpha);
    drawParts(painter, message, layout, frame.getMin());
    painter.popOpacity();
    context.play(parts);
    context.popReshape();
    context.popId();
    context.endPane();

    const std::optional<math::Vec2> pointer = context.getBackend().getPointer().getPosition();
    const bool inside = stack.isHeld(stacked) && pointer && stack.getArea(stacked).expanded(spacing).contains(*pointer);
    if (inside || isPointerOver(message) || isPressed(message)) {
        stack.hold(stacked);
    }
}

// The parts of a message line up along its middle, inside the padding of the image of a theme that paints messages with one: the picture or the indicator at the start, the title over the text, then the action and the close button at the end. A message that does not fill the width is as wide as its parts within it.
MessageView::Layout MessageView::layOut(const Message& message, float width, bool fill) {
    const Message::Content& content = *message.content;
    const float padding = context.getMetric(Theme::Metric::ControlPaddingX);
    const float paddingY = context.getMetric(Theme::Metric::ControlPaddingY);
    const float gap = context.getMetric(Theme::Metric::ContentSpacing);
    const float line = Typography::getLineHeight(context, Theme::Font::Body);
    const math::Insets edge = Surfaces::getPadding(context, Theme::Surface::Toast);
    const std::string_view title = context.getText(content.title);
    const std::string_view text = context.getText(content.text);
    const std::string_view action = context.getText(content.action);

    float leadSize = content.indicator == Message::Content::Indicator::None ? 0.0F : std::round(line * 1.5F);
    if (!content.icon.empty()) {
        leadSize = std::round(line * kIconLines);
    }

    const float close = content.closable ? line : 0.0F;
    const math::Vec2 actionSize = action.empty() ? math::Vec2{} : Typography::measure(context, Theme::Font::Button, action) + math::Vec2{padding, paddingY};
    const float tallest = std::max({leadSize, close, actionSize.y});
    const float row = std::max(line, tallest) + paddingY * 2.0F;

    // The picture or the indicator lies as far from the start as from the top and the bottom of a row, so it nests in the round end of a pill with the same margin all around.
    const float inset = (row - leadSize) * 0.5F;
    const float lead = leadSize > 0.0F ? inset + leadSize + gap : padding;
    const float fixed = lead + padding + edge.getHorizontal() + (actionSize.x > 0.0F ? actionSize.x + gap : 0.0F) + (close > 0.0F ? close + gap : 0.0F);
    const float room = std::max(0.0F, width - fixed);
    const math::Vec2 titleSize = title.empty() ? math::Vec2{} : Typography::measure(context, Theme::Font::Button, title, room);
    const math::Vec2 textSize = text.empty() ? math::Vec2{} : Typography::measure(context, Theme::Font::Body, text, room);
    const float between = !title.empty() && !text.empty() ? gap * 0.25F : 0.0F;
    const float block = titleSize.y + between + textSize.y;

    Layout layout;
    layout.size = {fill ? width : std::min(width, fixed + std::max(titleSize.x, textSize.x)), std::max(block, tallest) + paddingY * 2.0F + edge.getVertical()};

    // A pill rounds a message of one line at most, while the corners of controls and panels round the whole message.
    switch (message.content->style.corners) {
    case MessageStyle::Corners::Control:
        layout.radius = std::min(context.getMetric(Theme::Metric::ControlRadius), layout.size.y * 0.5F);
        break;
    case MessageStyle::Corners::Panel:
        layout.radius = std::min(context.getMetric(Theme::Metric::PanelRadius), layout.size.y * 0.5F);
        break;
    case MessageStyle::Corners::Pill:
        layout.radius = std::min(context.getMetric(Theme::Metric::ToastRadius), (row + edge.getVertical()) * 0.5F);
        break;
    }

    const float middle = (edge.top + layout.size.y - edge.bottom) * 0.5F;
    const float startX = edge.left + lead;
    float endX = layout.size.x - edge.right - padding;

    if (leadSize > 0.0F) {
        layout.lead = {edge.left + inset, middle - leadSize * 0.5F, leadSize, leadSize};
    }

    if (close > 0.0F) {
        layout.close = {endX - close, middle - close * 0.5F, close, close};
        endX -= close + gap;
    }

    if (actionSize.x > 0.0F) {
        layout.action = {endX - actionSize.x, middle - actionSize.y * 0.5F, actionSize.x, actionSize.y};
        endX -= actionSize.x + gap;
    }

    const float top = middle - block * 0.5F;
    layout.title = {startX, top, std::max(0.0F, endX - startX), titleSize.y};
    layout.text = {startX, top + titleSize.y + between, std::max(0.0F, endX - startX), textSize.y};
    return layout;
}

// A theme that paints messages with an image keeps its colors on it and gives the tone to the indicator, and otherwise the variant paints the message with the colors of its tone, a neutral message with the colors of tooltips and, when solid, a border that sets it apart from a dark screen.
MessageView::Colors MessageView::getColors(const Message::Content& content) const {
    const Widgets::ToneColors tone = Widgets::getToneColors(content.tone);
    const bool neutral = content.tone == Widgets::Tone::Neutral;
    if (context.getSurface(Theme::Surface::Toast) != nullptr) {
        const math::Color ink = context.getColor(Theme::Color::OnTooltip);
        return {.fill = context.getColor(Theme::Color::Tooltip), .border = std::nullopt, .ink = ink, .accent = neutral ? ink : context.getColor(tone.fill), .accentInk = neutral ? context.getColor(Theme::Color::Tooltip) : context.getColor(tone.ink)};
    }

    switch (content.variant) {
    case Message::Content::Variant::Soft: {
        // The pale color of a tone lies over the raised color, so the message stays opaque over whatever it covers.
        const math::Color accent = context.getColor(neutral ? Theme::Color::TextMuted : tone.fill);
        const math::Color raised = context.getColor(Theme::Color::Raised);
        const math::Color pale = context.getColor(neutral ? Theme::Color::Raised : tone.background);
        return {.fill = math::Color::lerp(raised, pale.withAlpha(1.0F), pale.a).withAlpha(raised.a), .border = accent.withAlpha(accent.a * 0.4F), .ink = context.getColor(neutral ? Theme::Color::Text : tone.text), .accent = accent, .accentInk = context.getColor(neutral ? Theme::Color::Raised : tone.ink)};
    }
    case Message::Content::Variant::Outline: {
        const math::Color accent = context.getColor(neutral ? Theme::Color::Text : tone.fill);
        return {.fill = context.getColor(Theme::Color::Raised), .border = context.getColor(neutral ? Theme::Color::BorderStrong : tone.fill), .ink = context.getColor(Theme::Color::Text), .accent = accent, .accentInk = context.getColor(neutral ? Theme::Color::Raised : tone.ink)};
    }
    case Message::Content::Variant::Solid:
        break;
    }

    const math::Color fill = context.getColor(neutral ? Theme::Color::Tooltip : tone.fill);
    const math::Color ink = context.getColor(neutral ? Theme::Color::OnTooltip : tone.ink);
    const std::optional<math::Color> border = neutral ? std::optional<math::Color>(context.getColor(Theme::Color::Border)) : std::nullopt;
    return {.fill = fill, .border = border, .ink = ink, .accent = ink, .accentInk = fill};
}

// The whole message takes the press that taps or swipes it, and the action and the close button over it take theirs first, also from screen readers, which read them as buttons after the message. A press lets the message go at once, and the next update tells the app.
void MessageView::drawParts(Painter& painter, Message& message, const Layout& layout, math::Vec2 origin) {
    const Message::Content& content = *message.content;
    AccessibilityTree& tree = context.getAccessibility();
    const Colors colors = getColors(content);
    const math::Rect2D frame{origin.x, origin.y, layout.size.x, layout.size.y};
    const bool pressable = message.phase == Message::Phase::Shown;
    // clang-format off
    const auto place = [&](const math::Rect2D& part) {
        return context.mirror(part.translated(origin), frame);
    };
    // clang-format on
    Surfaces::drawShadow(painter, context, frame, layout.radius, kShadowLift);
    Surfaces::draw(painter, context, Theme::Surface::Toast, frame, colors.fill, colors.border, layout.radius);

    message.bodyRegion->setInterest({.tap = true, .pansHorizontally = true});
    layer.showRegion(message.bodyRegion, frame, context.getPointerPane());
    const std::optional<PointerState::Press>& body = message.bodyRegion->getState().getPress();
    if (body && body->tapped && body->over == PointerRegion::kWhole && pressable) {
        context.playSound(Theme::Sound::Press);
        message.leave(Message::Reason::Tapped);
    }

    followSwipe(message, frame.width);
    message.bodyRegion->getState().settle();

    if (!layout.lead.isEmpty()) {
        paintLead(painter, content, colors, place(layout.lead));
    }

    Typography::drawParagraph(painter, context, Theme::Font::Button, place(layout.title), colors.ink, context.getText(content.title), Alignment::Start);
    Typography::drawParagraph(painter, context, Theme::Font::Body, place(layout.text), colors.ink, context.getText(content.text), Alignment::Start);

    if (!layout.action.isEmpty()) {
        const math::Rect2D area = place(layout.action);
        const float radius = area.height * 0.5F;
        const std::string_view action = context.getText(content.action);
        message.actionRegion->setInterest({.tap = true});
        const Widgets::Interaction pressed = Widgets::interactRegion(context, layer, message.actionRegion, area, context.getId("##action"));
        const ItemStack::Id item = pressed.id;
        tree.addButton(context, item, area, action);
        if (pressed.isHovered()) {
            Surfaces::fill(painter, area, colors.ink.withAlpha(colors.ink.a * (pressed.isPressed() ? 0.24F : 0.14F)), radius);
        }

        Typography::drawAligned(painter, context, Theme::Font::Button, area, colors.ink, action, Alignment::Center);

        if ((pressed.clicked || tree.takePress(item)) && pressable) {
            context.playSound(Theme::Sound::Press);
            message.leave(Message::Reason::Action);
        }
    }

    if (layout.close.isEmpty()) {
        return;
    }

    const math::Rect2D area = place(layout.close);
    if (!layout.action.isEmpty()) {
        const float gap = context.getMetric(Theme::Metric::ContentSpacing);
        const float divider = context.isRightToLeft() ? area.getRight() + gap * 0.5F : area.x - gap * 0.5F;
        Widgets::line(painter, {divider, area.y}, {divider, area.getBottom()}, context.getMetric(Theme::Metric::BorderWidth), colors.ink.withAlpha(colors.ink.a * 0.3F));
    }

    message.closeRegion->setInterest({.tap = true});
    const Widgets::Interaction pressed = Widgets::interactRegion(context, layer, message.closeRegion, area, context.getId("##close"));
    const ItemStack::Id item = pressed.id;
    tree.addButton(context, item, area, context.getText(EngineTexts::Id::Close));
    if (!Widgets::closeImage(painter, context, area, pressed.state)) {
        Widgets::cross(painter, area.getCenter(), area.height * 0.28F, context.getMetric(Theme::Metric::StrokeWidth), colors.ink.withAlpha(colors.ink.a * (pressed.isHovered() ? 1.0F : 0.75F)));
    }

    if ((pressed.clicked || tree.takePress(item)) && pressable) {
        message.leave(Message::Reason::Closed);
    }
}

// The picture of a message is round, such as the avatar of whoever wrote, and the faint disc of the ink holds its place until the picture arrives.
void MessageView::paintLead(Painter& painter, const Message::Content& content, const Colors& colors, const math::Rect2D& area) {
    if (content.icon.empty()) {
        paintIndicator(painter, content, colors, area);
        return;
    }

    const float radius = area.width * 0.5F;
    const graphics::Texture texture = context.getImage(content.icon, area.getSize());
    if (!texture.isValid()) {
        Surfaces::fill(painter, area, colors.ink.withAlpha(colors.ink.a * 0.2F), radius);
        return;
    }

    painter.drawImage(texture, area, math::Color::white(), {}, radius);
}

// The symbol of a tone is a mark inside a disc: a check for success, a cross for danger, an exclamation mark for a warning and an "i" for the other tones.
void MessageView::paintIndicator(Painter& painter, const Message::Content& content, const Colors& colors, const math::Rect2D& area) {
    const math::Vec2 center = area.getCenter();
    const float radius = area.width * 0.5F;
    const float stroke = std::max(context.getMetric(Theme::Metric::StrokeWidth), radius * 0.2F);
    const std::array<float, 4> round{radius, radius, radius, radius};
    switch (content.indicator) {
    case Message::Content::Indicator::Busy:
        Widgets::paintSpinner(painter, context, center, radius * 0.85F, colors.accent);
        context.requestFrame();
        return;
    case Message::Content::Indicator::Progress: {
        constexpr float kTop = -std::numbers::pi_v<float> * 0.5F;
        const math::Rect2D ring = area.inset(math::Insets::uniform(stroke * 0.5F));
        painter.drawShape({.bounds = ring, .radii = round, .color = math::Color::transparent(), .borderWidth = stroke, .borderColor = colors.accent.withAlpha(colors.accent.a * 0.3F)});

        if (content.progress > 0.0F) {
            painter.drawShape({.bounds = ring, .radii = round, .startAngle = kTop, .sweep = std::numbers::pi_v<float> * 2.0F * content.progress, .color = math::Color::transparent(), .borderWidth = stroke, .borderColor = colors.accent});
        }

        return;
    }
    case Message::Content::Indicator::Icon:
    case Message::Content::Indicator::None:
        break;
    }

    Surfaces::fill(painter, area, colors.accent, radius);

    switch (content.tone) {
    case Widgets::Tone::Success: {
        const float side = radius;
        Widgets::checkMark(painter, center - math::Vec2{side, side} * 0.5F, side, colors.accentInk);
        return;
    }
    case Widgets::Tone::Danger:
        Widgets::cross(painter, center, radius * 0.36F, stroke, colors.accentInk);
        return;
    case Widgets::Tone::Warning:
        Surfaces::fill(painter, {center.x - stroke * 0.5F, center.y - radius * 0.5F, stroke, radius * 0.62F}, colors.accentInk, stroke * 0.5F);
        Surfaces::fill(painter, math::Rect2D::fromCenter({center.x, center.y + radius * 0.42F}, {stroke * 1.2F, stroke * 1.2F}), colors.accentInk, stroke * 0.6F);
        return;
    case Widgets::Tone::Neutral:
    case Widgets::Tone::Accent:
    case Widgets::Tone::Information:
        break;
    }

    Surfaces::fill(painter, math::Rect2D::fromCenter({center.x, center.y - radius * 0.44F}, {stroke * 1.2F, stroke * 1.2F}), colors.accentInk, stroke * 0.6F);
    Surfaces::fill(painter, {center.x - stroke * 0.5F, center.y - radius * 0.14F, stroke, radius * 0.62F}, colors.accentInk, stroke * 0.5F);
}

bool MessageView::isPointerOver(const Message& message) noexcept {
    return message.bodyRegion->getState().isOver() || message.actionRegion->getState().isOver() || message.closeRegion->getState().isOver();
}

// A press on the message that the gesture arena gives to the swipe once it moves sideways past the slop drags it along, and the message leaves once it went far enough when the press lets go, flying out the way it went, or springs back to its place, as it does once the system cancels the press.
bool MessageView::isPressed(const Message& message) noexcept {
    return message.bodyRegion->getState().isPressed() || message.actionRegion->getState().isPressed() || message.closeRegion->getState().isPressed();
}

void MessageView::followSwipe(Message& message, float width) {
    const std::optional<PointerState::Press>& press = message.bodyRegion->getState().getPress();
    if (press && press->isHeld()) {
        message.swiping = press->won == GestureArena::Gesture::PanHorizontal;
        if (message.swiping) {
            message.swipe = press->position.x - press->start.x;
        }

        return;
    }

    if (message.swiping) {
        message.swiping = false;
        const bool cancelled = press && press->cancelled;
        if (!cancelled && std::fabs(message.swipe) > width * kSwipeShare) {
            message.leave(Message::Reason::Swiped);
        }
    }

    const float target = message.phase == Message::Phase::Leaving && message.reason == Message::Reason::Swiped ? std::copysign(width, message.swipe) : 0.0F;
    message.swipe += (target - message.swipe) * std::min(1.0F, context.getDeltaSeconds() * kSwipeSpeed);
    if (std::fabs(target - message.swipe) > kSettled) {
        context.requestFrame();
    }
}

void MessageView::describe(const Message& message) {
    const Message::Content& content = *message.content;
    spoken.clear();
    for (const TextValue* part : {&content.title, &content.text, &content.action}) {
        const std::string_view said = context.getText(*part);
        if (said.empty()) {
            continue;
        }

        if (!spoken.empty()) {
            spoken += endsSentence(spoken) ? " " : ". ";
        }

        spoken += said;
    }
}

// A part that ends with the mark of the end of a sentence already ends its sentence, so the next part follows it after a space alone.
bool MessageView::endsSentence(std::string_view text) noexcept {
    return text.ends_with('.') || text.ends_with('!') || text.ends_with('?');
}

} // namespace haylen::ui
