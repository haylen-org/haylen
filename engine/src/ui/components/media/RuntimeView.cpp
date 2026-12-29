#include "ui/components/media/RuntimeView.hpp"

#include <algorithm>
#include <memory>
#include <optional>

#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/platform/EmbeddedRuntime.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/TargetId.hpp"
#include "haylen/ui/input/ActionEvent.hpp"
#include "haylen/ui/input/GestureInterest.hpp"
#include "haylen/ui/input/KeyEvent.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "haylen/ui/input/PointerState.hpp"
#include "haylen/ui/input/TextEvent.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"
#include "ui/components/media/RuntimeFocus.hpp"

namespace haylen::ui {

void RuntimeView::describe(KindBuilder<RuntimeView>& builder) {
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    builder.name("RuntimeView");
    builder.property<&RuntimeView::runtime>("runtime", {.invalidation = Invalidation::kLayout | Invalidation::kPaint | Invalidation::kAccessibility, .minimum = 0.0, .flags = inspected});
    builder.choice<&RuntimeView::fit>("fit", {.invalidation = Invalidation::kLayout | Invalidation::kPaint, .flags = inspected});
    builder.choiceOf<Typography::kAlignments, &RuntimeView::alignX>("alignX", {.invalidation = Invalidation::kPaint, .flags = inspected});
    builder.choiceOf<Typography::kAlignments, &RuntimeView::alignY>("alignY", {.invalidation = Invalidation::kPaint, .flags = inspected});
}

// The view takes the pointer while it shows an app, which claims every pointer that goes down on it, so no area around it scrolls with a finger that the app follows.
PointerCoverage RuntimeView::getPointerCoverage() const noexcept {
    return getApp() != nullptr ? PointerCoverage::Take : Component::getPointerCoverage();
}

GestureInterest RuntimeView::getGestureInterest(const PointerEvent& down) const {
    return getApp() != nullptr ? GestureInterest{.claim = true} : Component::getGestureInterest(down);
}

bool RuntimeView::takesHoverAndWheel() const noexcept {
    return getApp() != nullptr;
}

// A pointer on the screen is a finger of the app, as a pen that touches the screen is, while the mouse and a pen that hovers move the mouse of the app.
void RuntimeView::handlePointer(InputContext&, const PointerEvent& event) {
    const std::shared_ptr<platform::EmbeddedRuntime> shown = getApp();
    if (shown == nullptr || placement.isEmpty()) {
        return;
    }

    const math::Vec2 position = toSurface(*shown, event.framebufferPosition);
    if (event.isOnScreen()) {
        sendTouch(*shown, event, position);
        return;
    }

    sendMouse(*shown, event, position);
}

// The back button of the platform and the keys that `keys` names stay with the app around the view.
bool RuntimeView::handleKey(InputContext&, const KeyEvent& event) {
    const std::shared_ptr<platform::EmbeddedRuntime> shown = getApp();
    if (shown == nullptr || event.fromBackButton || std::ranges::find(getCommon().keys, event.key) != getCommon().keys.end()) {
        return false;
    }

    platform::Event pressed;
    pressed.type = event.down && !event.cancelled ? platform::Event::Type::KeyDown : platform::Event::Type::KeyUp;
    pressed.key = event.key;
    pressed.repeat = event.repeat;
    pressed.typedOnScreen = event.typedOnScreen;
    pressed.modifiers = event.modifiers;
    pressed.posted = event.posted;
    shown->handleEvent(pressed);
    return true;
}

// The edits of a field of the app come through the text input that the app around the view shares with it, so only the characters of the keys reach the app here.
bool RuntimeView::handleText(InputContext&, const TextEvent& event) {
    const std::shared_ptr<platform::EmbeddedRuntime> shown = getApp();
    if (shown == nullptr || event.kind != TextEvent::Kind::Character) {
        return false;
    }

    platform::Event character;
    character.type = platform::Event::Type::Character;
    character.character = event.character;
    character.posted = event.posted;
    shown->handleEvent(character);
    return true;
}

// The navigation of the UI never moves the focus out of the app with the keys or the buttons that the app takes, besides the actions that `actions` names.
bool RuntimeView::handleAction(InputContext&, const ActionEvent& event) {
    return getApp() != nullptr && std::ranges::find(getCommon().actions, event.action) == getCommon().actions.end();
}

bool RuntimeView::describeAccessibility(Context&, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::PlayArea;
    element.label = title;
    element.actions = platform::AccessibilityElement::Activate;
    return true;
}

// A view that sizes the app to itself has no size of its own, and otherwise it takes the size of the app in points.
math::Vec2 RuntimeView::measureContent(LayoutContext&, const Constraints&) {
    return fit == Fit::Resize ? math::Vec2{} : natural;
}

void RuntimeView::render(Context& context, const math::Rect2D& bounds) {
    const std::shared_ptr<platform::EmbeddedRuntime> shown = findApp(context);
    if (shown == nullptr) {
        return;
    }

    if (fit == Fit::Resize) {
        resizeApp(context, *shown, bounds);
    }

    const math::Vec2 size = fit == Fit::Resize ? math::Vec2{} : shown->getSize() / context.getBackend().getPointsPerUnit();
    if (size != natural) {
        natural = size;
        invalidateLayout();
        invalidatePaint();
    }

    const graphics::Texture& texture = shown->getTexture();
    if (!(texture == picture)) {
        picture = texture;
        invalidatePaint();
    }

    const platform::EmbeddedRuntime::WindowRequests& requests = shown->getWindowRequests();
    title = requests.title;

    // The app places the text field that it edits for the input methods of the system where its picture lies on the screen.
    const math::Rect2D screen = context.getReshape().apply(getPicture(bounds, context.isRightToLeft()));
    const Backend& backend = context.getBackend();
    placement = math::Rect2D::fromMinMax(backend.toFramebuffer(screen.getMin()), backend.toFramebuffer(screen.getMax()));
    shown->setPlacement(placement);

    if (!getCommon().cursor && getPointerState().isOver()) {
        context.getBackend().setCursor(requests.cursor);
    }

    followFocus(context, shown, bounds);
}

std::shared_ptr<platform::EmbeddedRuntime> RuntimeView::findApp(Context& context) {
    const auto requested = static_cast<std::uint64_t>(runtime);
    std::shared_ptr<platform::EmbeddedRuntime> found = requested > 0 ? context.findRuntime(requested) : nullptr;
    if (found != nullptr && found->isDestroyed()) {
        found = nullptr;
    }

    if (found == getApp() && requested == appId) {
        return found;
    }

    // The input that a node of an earlier build of the GUI gave the same app stays with it.
    forgetPointers();
    if (focus != nullptr && (found == nullptr || !focus->isFor(*found))) {
        focus.reset();
    }

    app = found;
    appId = requested;
    focused = false;
    picture = {};
    natural = {};
    title.clear();
    invalidateLayout();
    invalidatePaint();
    return found;
}

std::shared_ptr<platform::EmbeddedRuntime> RuntimeView::getApp() const {
    std::shared_ptr<platform::EmbeddedRuntime> shown = app.lock();
    return shown != nullptr && !shown->isDestroyed() ? shown : nullptr;
}

// The surface takes the part of the screen that the view covers, at the density of the screen, which a surface too large for its pixels lowers, and the part of the safe area of the UI that the view covers.
void RuntimeView::resizeApp(Context& context, platform::EmbeddedRuntime& target, const math::Rect2D& bounds) {
    const Backend& backend = context.getBackend();
    const float pointsPerUnit = backend.getPointsPerUnit();
    const math::Rect2D screen = context.getReshape().apply(bounds);
    const math::Vec2 size = screen.getSize() * pointsPerUnit;
    const float longest = std::max(size.x, size.y);
    if (pointsPerUnit <= 0.0F || longest <= 0.0F) {
        return;
    }

    const float density = std::min(backend.getDensity().x / pointsPerUnit, static_cast<float>(platform::EmbeddedRuntime::kMaxSide) / longest);
    if (std::min(size.x, size.y) * density < 1.0F) {
        return;
    }

    const math::Rect2D safe = backend.getSafeRect();
    const math::Insets safeArea{
        .left = std::max(0.0F, safe.x - screen.x) * pointsPerUnit,
        .top = std::max(0.0F, safe.y - screen.y) * pointsPerUnit,
        .right = std::max(0.0F, screen.getRight() - safe.getRight()) * pointsPerUnit,
        .bottom = std::max(0.0F, screen.getBottom() - safe.getBottom()) * pointsPerUnit,
    };

    if (target.getSize() != size || target.getPixelDensity() != density || target.getSafeArea() != safeArea) {
        target.resize(size, density, safeArea);
    }
}

// The picture lies at the alignment of the view along each axis it leaves room on or spills over, where the start is the right of a right-to-left UI.
math::Rect2D RuntimeView::getPicture(const math::Rect2D& bounds, bool rightToLeft) const noexcept {
    if (fit == Fit::Resize || fit == Fit::Fill || natural.x <= 0.0F || natural.y <= 0.0F) {
        return bounds;
    }

    const float across = bounds.width / natural.x;
    const float down = bounds.height / natural.y;
    const float scale = fit == Fit::Contain ? std::min(across, down) : std::max(across, down);
    const math::Vec2 shown = natural * scale;
    Alignment horizontal = alignX;
    if (rightToLeft && alignX != Alignment::Center) {
        horizontal = alignX == Alignment::Start ? Alignment::End : Alignment::Start;
    }

    return {align(horizontal, bounds.x, bounds.width, shown.x), align(alignY, bounds.y, bounds.height, shown.y), shown.x, shown.y};
}

// A press on the view or a move of the focus onto it gives the app the input of the player, which stays with the app while the view holds the focus.
void RuntimeView::followFocus(Context& context, const std::shared_ptr<platform::EmbeddedRuntime>& shown, const math::Rect2D& bounds) {
    FocusNavigator& navigator = context.getFocus();
    const TargetId target = context.getId("##app");
    navigator.addTarget(target, bounds);
    const std::optional<PointerState::Press>& press = getPointerState().getPress();
    if (takeFocusRequest() || (press && press->began)) {
        Widgets::focusItem(context, target, bounds);
    }

    Widgets::showFocusRing(context, bounds, target, 0.0F);
    focused = navigator.getFocusedTarget() == target;
    if (!focused) {
        focus.reset();
        return;
    }

    if (focus == nullptr || !focus->isFor(*shown)) {
        focus = std::make_shared<RuntimeFocus>(shown);
    }
}

// The pixels of the surface of the app under a point of the framebuffer, which lies outside the surface while a pointer that pressed the view moves past it.
math::Vec2 RuntimeView::toSurface(const platform::EmbeddedRuntime& shown, math::Vec2 framebufferPosition) const noexcept {
    const math::Vec2 pixels = shown.getSize() * shown.getPixelDensity();
    return (framebufferPosition - placement.getMin()) * pixels / placement.getSize();
}

void RuntimeView::sendTouch(platform::EmbeddedRuntime& shown, const PointerEvent& event, math::Vec2 position) {
    using Phase = platform::Touches::Phase;
    std::optional<Phase> phase;
    switch (event.kind) {
    case PointerEvent::Kind::Down:
        phase = Phase::Began;
        break;
    case PointerEvent::Kind::Move:
        phase = Phase::Moved;
        break;
    case PointerEvent::Kind::Up:
        phase = Phase::Ended;
        break;
    case PointerEvent::Kind::Cancel:
        phase = Phase::Cancelled;
        break;
    case PointerEvent::Kind::Wheel:
    case PointerEvent::Kind::Enter:
    case PointerEvent::Kind::Leave:
        break;
    }

    if (!phase) {
        return;
    }

    const std::optional<platform::Pen> pen = event.device == PointerEvent::Device::Pen ? std::optional(event.pen) : std::nullopt;
    if (const std::optional<platform::Event> changed = touches.change(event.id, *phase, position, event.modifiers, pen)) {
        shown.handleEvent(*changed);
    }
}

// A press that the UI takes away from the view ends as the release of its button, and the mouse moves by the pixels it travelled since the event before it.
void RuntimeView::sendMouse(platform::EmbeddedRuntime& shown, const PointerEvent& event, math::Vec2 position) {
    using Type = platform::Event::Type;
    platform::Event pointer;
    pointer.position = position;
    pointer.modifiers = event.modifiers;
    pointer.mouseButton = event.button;
    pointer.fromPen = event.device == PointerEvent::Device::Pen;
    pointer.pen = event.pen;
    switch (event.kind) {
    case PointerEvent::Kind::Down:
        pointer.type = Type::MouseDown;
        break;
    case PointerEvent::Kind::Up:
    case PointerEvent::Kind::Cancel:
        pointer.type = Type::MouseUp;
        break;
    case PointerEvent::Kind::Move:
        pointer.type = Type::MouseMove;
        pointer.delta = mouse ? position - *mouse : math::Vec2{};
        break;
    case PointerEvent::Kind::Wheel:
        pointer.type = Type::MouseScroll;
        pointer.scroll = event.scroll;
        pointer.preciseScroll = event.preciseScroll;
        pointer.scrollPhase = event.scrollPhase;
        break;
    case PointerEvent::Kind::Enter:
        pointer.type = Type::MouseEnter;
        break;
    case PointerEvent::Kind::Leave:
        pointer.type = Type::MouseLeave;
        break;
    }

    mouse = event.kind == PointerEvent::Kind::Leave ? std::nullopt : std::optional(position);
    shown.handleEvent(pointer);
}

// The picture of the app fills the view over black where it leaves room.
void RuntimeView::paint(PaintContext& paintContext, Painter& painter) {
    const math::Rect2D& bounds = paintContext.getContent();
    painter.pushClip(bounds);
    painter.drawShape({.bounds = bounds, .color = math::Color::black()});
    if (picture.isValid()) {
        painter.drawImage(picture, getPicture(bounds, paintContext.getContext().isRightToLeft()));
    }

    painter.popClip();
}

// A view that no longer draws gives the input back, so a hidden app holds no key or finger down.
void RuntimeView::drawingStopped(Context&) {
    leave();
}

void RuntimeView::leave() {
    focus.reset();
    focused = false;
    forgetPointers();
}

void RuntimeView::forgetPointers() {
    const std::shared_ptr<platform::EmbeddedRuntime> shown = getApp();
    if (shown != nullptr && mouse) {
        platform::Event left;
        left.type = platform::Event::Type::MouseLeave;
        left.position = *mouse;
        shown->handleEvent(left);
    }

    mouse.reset();
    touches = {};
}

// The input stays with the app while the node that takes the place of this one when its GUI builds it again shows the same app.
void RuntimeView::saveKeptState(NodeStateStore::State& state) const {
    state.runtimeFocus = focus;
}

void RuntimeView::restoreKeptState(const NodeStateStore::State& state) {
    focus = state.runtimeFocus;
}

} // namespace haylen::ui
