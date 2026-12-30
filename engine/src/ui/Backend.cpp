#include "haylen/ui/Backend.hpp"

#include <algorithm>
#include <functional>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/InputClock.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/ui/NavigationInput.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "ui/ScrollArbiter.hpp"
#include "ui/editing/TextSession.hpp"
#include "ui/input/PointerQueue.hpp"

namespace haylen::ui {

// A box whose corners all round alike clips through the rounded clip of the renderer, and any other shape through a mask of the box.
void Backend::pushEffectClip(graphics2d::Renderer2D& renderer, const NodeEffect& effect) {
    if (effect.clip == Effects::Clip::Bounds) {
        renderer.pushClip(effect.bounds);
    } else if (isRoundClip(effect.shape)) {
        renderer.pushClip(effect.bounds, effect.shape.corners.front().radius.x);
    } else {
        renderer.pushMask({});
        renderer.drawBox(effect.bounds, effect.shape);
        renderer.endMaskShape();
    }
}

void Backend::popEffectClip(graphics2d::Renderer2D& renderer, const NodeEffect& effect) {
    if (effect.clip == Effects::Clip::Shape && !isRoundClip(effect.shape)) {
        renderer.popMask();
    } else {
        renderer.popClip();
    }
}

bool Backend::isRoundClip(const graphics2d::Box2D& shape) noexcept {
    const graphics2d::Box2D::Corner& first = shape.corners.front();
    // clang-format off
    return shape.polygon == nullptr && std::ranges::all_of(shape.corners, [&first](const graphics2d::Box2D::Corner& corner) {
        return corner.shape == graphics2d::Box2D::CornerShape::Round && corner.radius.x == first.radius.x && corner.radius.y == first.radius.x;
    });
    // clang-format on
}

Backend::Backend(Panes& framePanes, platform::Window& hostWindow, platform::System& hostSystem) : window(hostWindow), system(hostSystem), keys(hostWindow.hasKeyRepeats()), textSession(std::make_unique<TextSession>(hostWindow.getTextInput(), keys)), scrollArbiter(std::make_unique<ScrollArbiter>()), pointerQueue(std::make_unique<PointerQueue>()), panes(framePanes) {}

Backend::~Backend() = default;

TextSession& Backend::getTextSession() noexcept {
    return *textSession;
}

bool Backend::isEditingText() const noexcept {
    return textSession->getActiveField() != 0;
}

float Backend::getKeyboardOffset() const noexcept {
    return textSession->getKeyboardOffset();
}

float Backend::getKeyboardCover(const math::Rect2D& area) const noexcept {
    const math::Rect2D& keyboard = textSession->getKeyboardFrame();
    if (keyboard.isEmpty() || keyboard.getRight() <= area.x || keyboard.x >= area.getRight()) {
        return 0.0F;
    }

    return std::clamp(area.getBottom() - keyboard.getTop(), 0.0F, area.height);
}

std::optional<float> Backend::getKeyboardTop() const noexcept {
    const math::Rect2D& keyboard = textSession->getKeyboardFrame();
    if (keyboard.isEmpty()) {
        return std::nullopt;
    }

    return keyboard.getTop();
}

void Backend::noticeSafeArea(const graphics::Viewport& viewport) noexcept {
    safeRect = math::Rect2D::fromMinMax(toUi(viewport.getSafeRect().getMin()), toUi(viewport.getSafeRect().getMax()));
}

math::Rect2D Backend::getLiftedDisplayRect() const noexcept {
    return getDisplayRect().translated({0.0F, -getKeyboardOffset()});
}

math::Rect2D Backend::getLiftedSafeRect() const noexcept {
    return safeRect.translated({0.0F, -getKeyboardOffset()});
}

math::Rect2D Backend::getPopupArea() const noexcept {
    const math::Rect2D safe = getLiftedSafeRect();
    const float bottom = std::min(safe.getBottom(), getKeyboardTop().value_or(safe.getBottom()));
    const math::Vec2 minimum{safe.x + kPopupMargin, safe.y + kPopupMargin};
    const math::Vec2 maximum{std::max(minimum.x, safe.getRight() - kPopupMargin), std::max(minimum.y, bottom - kPopupMargin)};
    return math::Rect2D::fromMinMax(minimum, maximum);
}

void Backend::handleKey(const KeyEvent& event) {
    keys.handleKey(event);
}

bool Backend::handleText(const TextEvent& event) {
    switch (event.kind) {
    case TextEvent::Kind::Character:
        break;
    case TextEvent::Kind::Edit:
        textSession->receiveEdit(event.edit);
        break;
    case TextEvent::Kind::Action:
        return handleTextAction(event);
    case TextEvent::Kind::Autofill:
        textSession->receiveAutofill(event.edit);
        break;
    case TextEvent::Kind::Command:
        runEditCommand(event.edit.field, event.command);
        break;
    }

    return false;
}

// A command answers only the field that edits when the person picks it.
void Backend::runEditCommand(std::uint64_t field, platform::TextInput::EditCommand command) {
    if (field == 0 || field != textSession->getActiveField()) {
        return;
    }

    if (command != platform::TextInput::EditCommand::Paste) {
        textSession->receiveCommand(command);
        return;
    }

    // clang-format off
    std::function<void(platform::SystemAnswer, std::string)> paste = [this, field](platform::SystemAnswer answer, std::string text) {
        if (answer.state == platform::SystemAnswer::State::Granted) {
            textSession->receivePaste(field, std::move(text));
        }
    };
    // clang-format on
    system.readClipboard(lifetime.getLifetime().guard(std::move(paste)));
}

// A window that loses the focus never hears the fingers leave the trackpad or the keys go up, so they count as gone, and the press that the pointer holds ends in the next frame.
void Backend::setFocused(bool value) {
    if (value) {
        return;
    }

    focusLost = true;
    keys.clear();
    scrollArbiter->addWheel({}, true, platform::Event::ScrollPhase::Ended, platform::InputClock::toSeconds(inputClock()));
}

void Backend::loseInput() {
    setFocused(false);
    if (textSession->getActiveField() != 0) {
        textSession->notePress();
    }
}

void Backend::setKeyboardArea(const math::Rect2D& designArea) {
    textSession->setKeyboardFrame(designArea.isEmpty() ? math::Rect2D{} : math::Rect2D::fromMinMax(toUi(designArea.getMin()), toUi(designArea.getMax())));
}

void Backend::handlePointer(const PointerEvent& event) {
    if (event.isFingerLike()) {
        handleTouch(event);
    } else {
        handleMouse(event);
    }
}

void Backend::takePress(PointerEvent::Device device, std::uint64_t id) {
    if (device != PointerEvent::Device::Touch || primaryTouch == id) {
        pushPointer({.kind = PointerFrame::Input::Kind::Taken, .device = device});
    }
}

double Backend::getSampleTime(const PointerEvent& event) noexcept {
    return event.resampled ? 0.0 : event.inputTime;
}

input::MouseButton Backend::getPressButton(const PointerEvent& down) const {
    const bool secondary = !down.isFingerLike() && down.button == input::MouseButton::Left && down.modifiers.control && system.getInfo().os == platform::SystemInfo::Os::MacOs;
    return secondary ? input::MouseButton::Right : down.button;
}

// A pen that hovers, or that touches the screen as a precise pointer, moves the pointer of the UI as the mouse does, with what it reports, and a pen that lifts off the screen leaves it until it hovers again. A left press with the Control key held on a Mac reads as a right press, as every app of the Mac reads it, and its release lets go of the right button.
void Backend::handleMouse(const PointerEvent& event) {
    using Kind = PointerEvent::Kind;
    const PointerFrame::Input place{.kind = PointerFrame::Input::Kind::Position, .device = event.device, .position = event.position, .pen = event.pen, .hovering = event.hovering, .precise = event.precise, .time = getSampleTime(event)};
    switch (event.kind) {
    case Kind::Move:
        pointerPosition = event.framebufferPosition;
        pushPointer(place);
        break;
    case Kind::Down:
    case Kind::Up:
    case Kind::Cancel: {
        const bool down = event.kind == Kind::Down;
        input::MouseButton button = event.button;
        if (button == input::MouseButton::Left && down) {
            controlClick = getPressButton(event) == input::MouseButton::Right;
        }

        if (button == input::MouseButton::Left && controlClick) {
            button = input::MouseButton::Right;
            controlClick = down;
        }

        if (down) {
            ++pressCount;
        }

        pointerPosition = event.framebufferPosition;
        pushPointer(place);
        pushPointer({.kind = PointerFrame::Input::Kind::Button, .device = event.device, .button = button, .down = down, .cancelled = event.kind == Kind::Cancel, .modifiers = event.modifiers, .pen = event.pen, .precise = event.precise, .time = event.inputTime});
        if (!down && event.device == PointerEvent::Device::Pen) {
            pushPointer({.kind = PointerFrame::Input::Kind::Position, .device = event.device});
            pointerPosition.reset();
        }

        break;
    }
    case Kind::Wheel: {
        if (event.rotation != 0.0F) {
            scrollArbiter->addRotary(event.rotation);
            break;
        }

        // Shift turns a wheel that only scrolls up and down sideways, as macOS does for every app.
        const bool sideways = !event.preciseScroll && event.modifiers.shift && event.scroll.x == 0.0F;
        scrollArbiter->addWheel(sideways ? math::Vec2{event.scroll.y, 0.0F} : event.scroll, event.preciseScroll, event.scrollPhase, event.inputTime);
        break;
    }
    case Kind::Leave:
        pushPointer({.kind = PointerFrame::Input::Kind::Position, .device = event.device});
        pointerPosition.reset();
        break;
    case Kind::Enter:
        break;
    }
}

// The UI follows one pointer, so the first finger down drives it until it lifts and other fingers stay with the app. Only a finger that lands on an area that a finger scrolls goes on with that scroll at once, and one that stays there goes on once the other lifts, so two thumbs scroll a list in turns. A pen that touches the screen and scrolls the areas drives it as a finger with what it reports. While a field edits, a finger that presses outside it is held from the pointer of the UI, so the editing never ends at the press: the areas scroll under it and the field keeps editing, and only a finger that lifts within the slop presses, as a tap that ends the editing and presses what it tapped. The pointer stands where a held finger landed for one frame and where it lifted for another, as with a finger that presses, so the area under it takes a finger that landed and lifted between two frames. A finger on a handle of the field or on the edit menu of the UI belongs to that control alone and never presses.
void Backend::handleTouch(const PointerEvent& event) {
    const PointerFrame::Input place{.kind = PointerFrame::Input::Kind::Position, .device = event.device, .position = event.position, .pen = event.pen, .time = getSampleTime(event)};
    const PointerFrame::Input press{.kind = PointerFrame::Input::Kind::Button, .device = event.device, .down = true, .modifiers = event.modifiers, .pen = event.pen, .time = event.inputTime};
    switch (event.kind) {
    case PointerEvent::Kind::Down:
        ++pressCount;
        fingers.push_back({.id = event.id, .position = event.position, .framebufferPosition = event.framebufferPosition});
        if (primaryTouch && event.id != *primaryTouch) {
            touchShared = true;
            if (scrollArbiter->isScrollingAt(event.position)) {
                handOver(fingers.back(), event.inputTime);
            }
        }

        if (!primaryTouch) {
            primaryTouch = event.id;
            touchShared = false;
            pointerPosition = event.framebufferPosition;
            pushPointer(place);

            fingerOnEditingControl = textSession->isOnEditingControl(event.position);
            if (fingerOnEditingControl) {
                break;
            }

            if (textSession->getActiveField() != 0 && !textSession->getFieldBounds().contains(event.position)) {
                scrollArbiter->holdFinger(event.position, event.inputTime);
                pointerQueue->endFrame();
            } else {
                pushPointer(press);
            }
        }

        break;
    case PointerEvent::Kind::Move:
        if (const auto finger = std::ranges::find(fingers, event.id, &Finger::id); finger != fingers.end()) {
            finger->position = event.position;
            finger->framebufferPosition = event.framebufferPosition;
        }

        if (primaryTouch == event.id) {
            pointerPosition = event.framebufferPosition;
            pushPointer(place);
            scrollArbiter->moveFinger(event.position, getSampleTime(event));
        }

        break;
    case PointerEvent::Kind::Up:
    case PointerEvent::Kind::Cancel: {
        std::erase_if(fingers, [&event](const Finger& finger) { return finger.id == event.id; });
        if (primaryTouch != event.id) {
            break;
        }

        const auto next = std::ranges::find_if(fingers, [this](const Finger& finger) { return scrollArbiter->isScrollingAt(finger.position); });
        if (event.kind == PointerEvent::Kind::Up && next != fingers.end()) {
            handOver(*next, event.inputTime);
            break;
        }

        // The release happens where the finger lifted, and the pointer leaves with the finger in the next frame, so nothing stays hovered. A held finger that lifts within the slop presses there as a tap, and each release keeps whether it taps until a frame reads it.
        if (fingerOnEditingControl) {
            pushPointer(place);
            pushPointer({.kind = PointerFrame::Input::Kind::Position, .device = event.device});
            pointerPosition.reset();
            primaryTouch.reset();
            fingerOnEditingControl = false;
            break;
        }

        const bool lifted = event.kind == PointerEvent::Kind::Up;
        const bool held = scrollArbiter->isHoldingFinger();
        const bool tapped = scrollArbiter->releaseFinger(event.inputTime, lifted) && !touchShared;

        // A lift repeats the last place of the finger, which would read as a finger that slowed down, so its place is no sample of the speed.
        PointerFrame::Input lift = place;
        lift.time = 0.0;
        pushPointer(lift);

        if (tapped) {
            pushPointer(press);
        }

        if (!held || tapped) {
            PointerFrame::Input release = press;
            release.down = false;
            release.cancelled = !lifted;
            pushPointer(release);
        } else {
            pointerQueue->endFrame();
        }

        pushPointer({.kind = PointerFrame::Input::Kind::Position, .device = event.device});
        pointerPosition.reset();
        primaryTouch.reset();
        break;
    }
    case PointerEvent::Kind::Wheel:
    case PointerEvent::Kind::Enter:
    case PointerEvent::Kind::Leave:
        break;
    }
}

void Backend::handOver(const Finger& finger, double seconds) {
    primaryTouch = finger.id;
    pointerPosition = finger.framebufferPosition;
    pushPointer({.kind = PointerFrame::Input::Kind::Handover, .device = PointerEvent::Device::Touch, .position = finger.position, .time = seconds});
    scrollArbiter->replaceFinger(finger.position, seconds);
}

void Backend::pushPointer(const PointerFrame::Input& input) {
    pointerQueue->push(input, pointer);
}

// The inputs of the pointer that the frame reads fill the pointer frame, and a window that lost the focus ends the press that the pointer held.
void Backend::takePointerInputs(float seconds) {
    if (focusLost) {
        pointer.clear();
        focusLost = false;
    }

    for (const PointerFrame::Input& input : pointerQueue->take(pointer)) {
        pointer.apply(input);
    }

    pointer.advance(seconds);
}

// Tab moves to the next control and tab with shift to the one before, as the keys of a physical keyboard do, while a field that types tabs takes the first alone and the editor of the field applies a submit, cancel or dismiss itself.
bool Backend::handleTextAction(const TextEvent& event) {
    const std::uint64_t field = textSession->getActiveField();
    if (field == 0 || event.edit.field != field) {
        return false;
    }

    const platform::TextInput::Action action = event.action;
    const bool movesFocus = action == platform::TextInput::Action::Previous || (action == platform::TextInput::Action::Next && !textSession->isTypingTabs());
    if (!movesFocus) {
        textSession->receiveAction(action);
    }

    return movesFocus;
}

std::bitset<NavigationInput::kActionCount> Backend::findUpActions(const input::Input& input, const NavigationInput& navigation, const std::bitset<NavigationInput::kActionCount>& withheld) const {
    std::bitset<NavigationInput::kActionCount> up = withheld;
    if (!isEditingText()) {
        return up;
    }

    for (std::size_t index = 0; index < NavigationInput::kActionCount; ++index) {
        for (const input::ActionMap::Binding& binding : navigation.getBindings(static_cast<NavigationInput::Action>(index))) {
            if (binding.source == input::ActionMap::Binding::Source::Key && input.isKeyDown(binding.key)) {
                up.set(index);
            }
        }
    }

    return up;
}

void Backend::setTouch(const FlingLimits& flings, float slopPoints) noexcept {
    flingLimits = flings;
    scrollArbiter->setSlop(slopPoints);
}

bool Backend::isFlingWaiting() const {
    const std::optional<math::Vec2> held = scrollArbiter->findLiftVelocity();
    const std::optional<math::Vec2> velocity = held ? held : pointerQueue->findReleaseVelocity(pointer);
    return velocity && velocity->getLength() * getPointsPerUnit() > flingLimits.minimumSpeed;
}

// A frame that a failed script left open closes its panes first.
void Backend::beginFrame(float deltaSeconds, const graphics::Viewport& viewport, const input::Input& input, const NavigationInput& navigation, const std::bitset<NavigationInput::kActionCount>& withheld) {
    if (frameActive) {
        panes.recover();
        frameActive = false;
    }

    const math::Rect2D visible = viewport.getVisibleRect();
    density = viewport.getPixelsPerUnit() * scale;
    pointsPerUnit = std::min(density.x, density.y) / window.getPixelDensity();
    scrollArbiter->setPointsPerUnit(pointsPerUnit);
    origin = visible.getMin();
    framebufferOrigin = viewport.toFramebuffer(origin);
    displaySize = {visible.width / scale, visible.height / scale};
    noticeSafeArea(viewport);

    // The pointer keeps its place on the screen when design space moves under it, such as after the app changes its scaling.
    if (pointerPosition) {
        pushPointer({.kind = PointerFrame::Input::Kind::Position, .device = pointerQueue->getDevice(), .position = toUi(viewport.toDesign(*pointerPosition))});
    }

    // The presses and releases of this frame reach the pointer frame now, so a press that lets go now still holds the UI in place for the frame of its release. A held finger holds it too, and so do the presses still in the queue, such as the tap of a held finger that lifted.
    const float seconds = std::max(deltaSeconds, 1.0F / 1000.0F);
    const bool pointerDown = pointer.isAnyDown() || pointerQueue->hasButton() || scrollArbiter->isFollowingFinger();
    textSession->beginFrame(viewport, scale, scrollArbiter->getDragSlop(), deltaSeconds, pointerDown);
    takePointerInputs(seconds);
    keys.beginFrame(seconds, navigation, findUpActions(input, navigation, withheld));

    ++frame;
    touchControls.clear();
    requestedCursor.reset();
    player.beginFrame();
    panes.beginFrame(getDisplayRect());
    drawnPanes.clear();
    fades.clear();
    effects.clear();

    // A press that came after a finger lifted and waits for the next frame meets the content where it was as that press landed, so a finger catches a fling that a frozen app has not shown yet.
    const double now = platform::InputClock::toSeconds(inputClock());
    scrollArbiter->beginFrame(deltaSeconds, std::min(now, pointerQueue->findPressTime().value_or(now)), pointer);
    frameActive = true;
}

bool Backend::isPointerIn(const math::Rect2D& area) const {
    const std::optional<math::Vec2> place = pointer.getPosition();
    return place && area.intersection(panes.getClip()).contains(*place);
}

std::optional<math::Rect2D> Backend::placeTooltip(math::Vec2 size) {
    const std::optional<math::Vec2> pointed = getTooltipReference();
    if (!pointed) {
        return std::nullopt;
    }

    // A tooltip of a hover measures from one point after the pointer, and one that showed in the frame before tries its side first, so it never flips back and forth by an edge of the display.
    const math::Vec2 reference{pointed->x + kTooltipHoverShift, pointed->y};
    if (tooltipFrame + 1 != frame) {
        tooltipSide.reset();
    }

    tooltipFrame = frame;

    // A finger, or a pen that scrolls as one, hides what lies under it, so its tooltip hangs above it, and a tooltip of the mouse or a pen that hovers lies below and after the arrow of the cursor.
    PopupPlacement::Request request{.size = size, .area = getPopupArea()};
    if (pointer.isFingerLike()) {
        request.anchor = {reference.x, reference.y, 0.0F, 0.0F};
        request.side = tooltipSide.value_or(PopupPlacement::Side::Top);
        request.align = PopupPlacement::Align::Center;
        request.gap = kTooltipFingerGap;
    } else {
        request.anchor = {reference.x + kTooltipMouseGapX, reference.y - kTooltipClearBeforeY, 0.0F, kTooltipClearBeforeY + kTooltipMouseGapY};
        request.side = tooltipSide.value_or(PopupPlacement::Side::Bottom);
    }

    const PopupPlacement::Placement placement = PopupPlacement::place(request);
    tooltipSide = placement.side;
    return placement.frame;
}

// A tooltip measures from the pointer rounded down to a pixel, so its edges stay on the pixels of the screen as it follows the pointer.
std::optional<math::Vec2> Backend::getTooltipReference() const {
    const std::optional<math::Vec2> place = pointer.getPosition();
    if (!place) {
        return std::nullopt;
    }

    const math::Vec2 pixels = getDensity();
    return math::Vec2{LayoutContext::floorTo(place->x, pixels.x), LayoutContext::floorTo(place->y, pixels.y)};
}

void Backend::addTouchControl(const math::Rect2D& area) {
    touchControls.push_back(math::Rect2D::fromMinMax(toDesign(area.getMin()), toDesign(area.getMax())));
}

bool Backend::hasWaitingPointer() const {
    return !pointerQueue->empty();
}

bool Backend::isSettling() const {
    return hasWaitingPointer() || keys.hasWaitingPresses() || textSession->isLifting() || scrollArbiter->isFollowingFinger() || scrollArbiter->isWaitingForPause();
}

// The pane of the GUIs clips what it paints to its area, as a window of its own would.
void Backend::beginPane(const Panes::Options& options) {
    panes.begin(options);
}

void Backend::endPane() {
    panes.end();
}

// The segment keeps the clip at this point, which tools read back with `inspect`.
void Backend::addSegment(const DrawListPlayer::Segment& segment) {
    DrawListPlayer::Segment placed = segment;
    placed.placeClip = panes.getClip();
    record(Panes::Command::Kind::Segment, player.add(placed));
}

void Backend::pushFade(const Fade& fade) {
    fades.push_back(fade);
    record(Panes::Command::Kind::PushFade, fades.size() - 1);
}

void Backend::popFade() {
    record(Panes::Command::Kind::PopFade, 0);
}

std::size_t Backend::pushEffect(std::shared_ptr<const NodeEffect> effect) {
    const bool grouped = effect->grouped;
    effects.push_back(std::move(effect));
    const std::size_t index = effects.size() - 1;
    if (grouped) {
        record(Panes::Command::Kind::PushGroup, index);
    }

    return index;
}

void Backend::popEffect(std::size_t index) {
    if (effects[index]->grouped) {
        record(Panes::Command::Kind::PopGroup, index);
    }
}

void Backend::pushEffectClip(std::size_t index) {
    record(Panes::Command::Kind::PushEffectClip, index);
}

void Backend::popEffectClip(std::size_t index) {
    record(Panes::Command::Kind::PopEffectClip, index);
}

// The paint of the GUIs goes into the pane that is open, and a GUI paints nothing outside every pane.
void Backend::record(Panes::Command::Kind kind, std::size_t index) {
    if (!panes.isOpen()) {
        throw std::logic_error("Haylen hit an internal error while it drew the interface. Please report it.");
    }

    panes.record({.kind = kind, .index = index, .clip = panes.getClip()});
}

// The cursor shows the arrow unless a control of the GUIs under the pointer asked for another one in this frame.
void Backend::render(graphics2d::Renderer2D& renderer) {
    if (!frameActive) {
        return;
    }

    frameActive = false;
    textSession->publish();
    const platform::Window::Cursor wanted = requestedCursor.value_or(platform::Window::Cursor::Default);
    if (wanted != cursor) {
        cursor = wanted;
        window.setCursor(wanted);
    }

    panes.takeGroup(nullptr, stackedPanes);
    drawPanes(renderer, stackedPanes);
}

void Backend::renderPanes(graphics2d::Renderer2D& renderer, const void* group) {
    panes.takeGroup(group, stackedPanes);
    drawPanes(renderer, stackedPanes);
}

// The canvas maps UI coordinates to the visible area at the scale of the UI, so the draws of the components keep their UI coordinates. The debug drawings, in the units of the worlds of the app, stay out of it.
void Backend::drawPanes(graphics2d::Renderer2D& renderer, std::span<const Panes::Pane* const> stacked) {
    if (std::ranges::all_of(stacked, [](const Panes::Pane* pane) { return pane->first == pane->last; })) {
        return;
    }

    graphics2d::Camera2D camera;
    camera.anchor = graphics2d::Camera2D::Anchor::TopLeft;
    camera.setZoom({scale, scale});
    renderer.beginWorld(camera, {.debugDrawings = false});
    rendering = &renderer;
    replayPanes(stacked);
    rendering = nullptr;
}

// A surface clears its target in every frame it draws, so a surface without GUIs shows its clear color alone.
void Backend::renderInto(graphics2d::Renderer2D& renderer, const graphics::RenderTarget& target, math::Color clear) {
    if (!frameActive) {
        return;
    }

    frameActive = false;
    textSession->publish();
    panes.takeGroup(nullptr, stackedPanes);

    graphics2d::Camera2D camera;
    camera.anchor = graphics2d::Camera2D::Anchor::TopLeft;
    camera.setZoom(density);
    renderer.beginTarget(target, camera, {.clear = clear, .debugDrawings = false});
    rendering = &renderer;
    replayPanes(stackedPanes);
    rendering = nullptr;
}

void Backend::replayPanes(std::span<const Panes::Pane* const> stacked) {
    for (const Panes::Pane* pane : stacked) {
        if (std::ranges::find(drawnPanes, pane->id) == drawnPanes.end()) {
            drawnPanes.push_back(pane->id);
        }

        for (std::size_t index = pane->first; index < pane->last; ++index) {
            replay(pane->commands[index]);
        }
    }
}

Backend::Cut Backend::getCut() const {
    const std::optional<Panes::Id> current = panes.getCurrent();
    const Panes::Pane* pane = current ? panes.find(*current) : nullptr;
    if (pane == nullptr) {
        throw std::logic_error("Haylen hit an internal error while it drew the interface. Please report it.");
    }

    return {.pane = pane->id, .command = pane->commands.size()};
}

std::optional<Panes::Id> Backend::findPointerBase(math::Vec2 point) const {
    const std::optional<Panes::Id> pane = findPointerPane(point);
    return pane ? std::optional(panes.findBase(*pane, frameActive)) : std::nullopt;
}

bool Backend::isPaneOver(Panes::Id pane, Panes::Id under) const noexcept {
    const std::span<const Panes::Id> over = getPanesOver(under);
    return std::ranges::find(over, pane) != over.end();
}

std::span<const Panes::Id> Backend::getPanesOver(Panes::Id under) const noexcept {
    const auto lower = std::ranges::find(drawnPanes, under);
    return lower == drawnPanes.end() ? std::span<const Panes::Id>() : std::span(std::next(lower), drawnPanes.end());
}

bool Backend::isPaintingIn(Panes::Id pane, const math::Rect2D& area) const {
    const Panes::Pane* drawn = panes.find(pane);
    if (drawn == nullptr) {
        return false;
    }

    // clang-format off
    return std::ranges::any_of(drawn->commands, [this, &area](const Panes::Command& command) {
        if (command.kind != Panes::Command::Kind::Segment) {
            return false;
        }

        const DrawListPlayer::Segment& segment = player.getSegment(command.index);
        const math::Rect2D clip = DrawListPlayer::mapClip(segment, command.clip);
        return !DrawListPlayer::getPainted(segment).intersection(clip).intersection(area).isEmpty();
    });
    // clang-format on
}

math::Rect2D Backend::getTakenArea(Panes::Id pane) const noexcept {
    const Panes::Pane* drawn = panes.find(pane);
    const bool inFront = drawn != nullptr && (drawn->stack != Panes::Stack::Base || drawn->raised > 0);
    return inFront && drawn->input ? drawn->area : math::Rect2D{};
}

// The commands before the cut balance their pushes and pops, so the pushes that are still open at the cut open again first and the pops after the cut close them. The panes go by their ids, since a pane that begins later may move the storage of the panes.
void Backend::replayFrom(graphics2d::Renderer2D& renderer, const Cut& cut) {
    const auto first = std::ranges::find(drawnPanes, cut.pane);
    const Panes::Pane* pane = panes.find(cut.pane);
    if (first == drawnPanes.end() || pane == nullptr) {
        return;
    }

    reopened.clear();
    const std::vector<Panes::Command>& commands = pane->commands;
    for (std::size_t index = 0; index < cut.command && index < commands.size(); ++index) {
        switch (commands[index].kind) {
        case Panes::Command::Kind::PushFade:
        case Panes::Command::Kind::PushGroup:
        case Panes::Command::Kind::PushEffectClip:
            reopened.push_back(&commands[index]);
            break;
        case Panes::Command::Kind::PopFade:
        case Panes::Command::Kind::PopGroup:
        case Panes::Command::Kind::PopEffectClip:
            reopened.pop_back();
            break;
        case Panes::Command::Kind::Segment:
            break;
        }
    }

    rendering = &renderer;
    for (const Panes::Command* command : reopened) {
        replay(*command);
    }

    for (std::size_t index = cut.command; index < commands.size(); ++index) {
        replay(commands[index]);
    }

    for (auto later = std::next(first); later != drawnPanes.end(); ++later) {
        for (const Panes::Command& command : panes.find(*later)->commands) {
            replay(command);
        }
    }

    rendering = nullptr;
}

void Backend::replay(const Panes::Command& command) {
    graphics2d::Renderer2D& renderer = *rendering;
    switch (command.kind) {
    case Panes::Command::Kind::Segment: {
        player.take(command.index);
        const DrawListPlayer::Segment& segment = player.getSegment(command.index);
        const math::Rect2D clip = DrawListPlayer::mapClip(segment, command.clip);
        if (!clip.isEmpty()) {
            player.play(renderer, segment, clip);
        }

        break;
    }
    case Panes::Command::Kind::PushFade:
        renderer.pushFade(fades[command.index].area, fades[command.index].edges);
        break;
    case Panes::Command::Kind::PopFade:
        renderer.popFade();
        break;
    case Panes::Command::Kind::PushGroup:
        // The group draws within the clip around the node, so a blur or a shadow of a node in a scroll area stays inside the area.
        renderer.pushClip(command.clip);
        renderer.beginGroup(effects[command.index]->group);
        break;
    case Panes::Command::Kind::PopGroup:
        renderer.endGroup();
        renderer.popClip();
        break;
    case Panes::Command::Kind::PushEffectClip:
        pushEffectClip(renderer, *effects[command.index]);
        break;
    case Panes::Command::Kind::PopEffectClip:
        popEffectClip(renderer, *effects[command.index]);
        break;
    }
}

} // namespace haylen::ui
