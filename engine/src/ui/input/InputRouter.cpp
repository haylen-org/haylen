#include "haylen/ui/input/InputRouter.hpp"

#include <algorithm>
#include <cstddef>
#include <exception>
#include <ranges>
#include <span>
#include <utility>

#include "haylen/core/FailureList.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/platform/InputClock.hpp"

namespace haylen::ui {

void InputRouter::setMapping(const graphics::Viewport* value, math::Vec2 designOrigin, float designScale) noexcept {
    viewport = value;
    origin = designOrigin;
    scale = designScale;
}

// An input without the time of its system, such as one that an app posts, reads as taken now.
void InputRouter::queue(const platform::Event& event) {
    if (!event.isInput()) {
        return;
    }

    queued.push_back(event);
    if (queued.back().time == 0) {
        queued.back().time = platform::InputClock::now();
    }
}

// Two cancels of one frame act as one that ends the presses of both.
void InputRouter::queueCancel(Presses presses) noexcept {
    const bool all = presses == Presses::All || (queuedCancel && queuedCancel->presses == Presses::All);
    queuedCancel = QueuedCancel{.place = queued.size(), .presses = all ? Presses::All : Presses::OnScreen};
}

// The two lists trade places, so the events of every frame reuse the storage of the frame before. The fingers that lifted in the frame before left the app with it.
void InputRouter::handleQueued() {
    liftedTouches.clear();
    std::swap(queued, handling);
    const std::optional<QueuedCancel> waiting = std::exchange(queuedCancel, std::nullopt);
    core::FailureList failures;
    for (std::size_t index = 0; index <= handling.size(); ++index) {
        try {
            if (waiting && waiting->place == index) {
                cancelPointers(waiting->presses);
            }

            if (index < handling.size()) {
                static_cast<void>(handle(handling[index]));
            }
        } catch (...) {
            failures.add(std::current_exception());
        }
    }

    handling.clear();
    failures.raise();
}

// A layer may take another input while it handles its cancel, so the loop reaches the presses by index. The mouse hovers again from there, whose release may never come once another window has the focus, and a finger keeps its answer until it lifts.
void InputRouter::cancelPointers(Presses presses) {
    const bool all = presses == Presses::All;
    for (std::size_t index = 0; index < pointers.size(); ++index) {
        if (pointers[index].holder == 0 || (!all && !pointers[index].latest.isOnScreen())) {
            continue;
        }

        PointerEvent end = pointers[index].latest;
        end.kind = PointerEvent::Kind::Cancel;
        end.button = pointers[index].button;
        static_cast<void>(routeHeld(std::exchange(pointers[index].holder, 0), end));
    }

    if (all) {
        std::erase_if(pointers, [](const PointerPress& press) { return !press.latest.isOnScreen(); });
    }
}

math::Vec2 InputRouter::toUi(math::Vec2 framebufferPoint) const noexcept {
    const math::Vec2 design = viewport != nullptr ? viewport->toDesign(framebufferPoint) : framebufferPoint;
    return (design - origin) / scale;
}

PointerEvent InputRouter::makePointer(const platform::Event& event, PointerEvent::Kind kind, PointerEvent::Device device, std::uint64_t id, math::Vec2 framebufferPoint) const {
    PointerEvent pointer{
        .id = id,
        .kind = kind,
        .device = device,
        .position = toUi(framebufferPoint),
        .framebufferPosition = framebufferPoint,
        .button = event.mouseButton,
        .modifiers = event.modifiers,
        .time = time,
        .inputTime = platform::InputClock::toSeconds(event.time != 0 ? event.time : platform::InputClock::now()),
        .resampled = event.resampled,
        .scroll = event.scroll,
        .preciseScroll = event.preciseScroll,
        .scrollPhase = event.scrollPhase,
        .rotation = event.rotation,
    };

    // A pen that hovers above the screen arrives as the mouse, with what it reports in the event.
    if (device == PointerEvent::Device::Mouse && event.fromPen) {
        pointer.device = PointerEvent::Device::Pen;
        pointer.pen = event.pen;
        pointer.hovering = true;
    }

    return pointer;
}

// A pen that touches the screen arrives as a finger whose point is from the pen, with what it reports in the point.
PointerEvent InputRouter::makeTouch(const platform::Event& event, PointerEvent::Kind kind, const platform::TouchPoint& touch) const {
    PointerEvent pointer = makePointer(event, kind, PointerEvent::Device::Touch, touch.id, touch.position);
    if (touch.fromPen) {
        pointer.device = PointerEvent::Device::Pen;
        pointer.pen = touch.pen;
    }

    return pointer;
}

// The mouse that a finger drives for the app through `input.touchAsMouse` reaches the app alone, since the UI follows the finger itself. The pointer of a display that a plugin provides points at that display, which shows no GUI of the window. A scroll and the mouse that enters or leaves carry no place of their own, so they take the last place of the mouse.
bool InputRouter::handle(const platform::Event& event) {
    using Type = platform::Event::Type;
    using Kind = PointerEvent::Kind;
    if (event.isPointerOfProvidedDisplay()) {
        return false;
    }

    const math::Vec2 lastPlace = mousePosition ? mouseFramebufferPosition : event.position;
    switch (event.type) {
    case Type::KeyDown:
    case Type::KeyUp:
        return handle(KeyEvent{.key = event.key, .down = event.type == Type::KeyDown, .repeat = event.repeat, .modifiers = event.modifiers, .typedOnScreen = event.typedOnScreen, .fromBackButton = event.fromBackButton, .posted = event.posted});
    case Type::Character:
        return handle(TextEvent{.kind = TextEvent::Kind::Character, .character = event.character, .posted = event.posted});
    case Type::TextEdited:
        return handle(TextEvent{.kind = TextEvent::Kind::Edit, .edit = event.textEdit});
    case Type::TextAction:
        return handle(TextEvent{.kind = TextEvent::Kind::Action, .edit = event.textEdit, .action = event.textAction});
    case Type::TextAutofilled:
        return handle(TextEvent{.kind = TextEvent::Kind::Autofill, .edit = event.textEdit});
    case Type::TextCommand:
        return handle(TextEvent{.kind = TextEvent::Kind::Command, .edit = event.textEdit, .command = event.textCommand});
    case Type::MouseDown:
    case Type::MouseUp:
    case Type::MouseMove: {
        if (event.fromTouch) {
            return false;
        }

        const Kind kind = event.type == Type::MouseDown ? Kind::Down : (event.type == Type::MouseUp ? Kind::Up : Kind::Move);
        return handle(makePointer(event, kind, PointerEvent::Device::Mouse, 0, event.position));
    }
    case Type::MouseScroll:
    case Type::Rotary:
        return !event.fromTouch && handle(makePointer(event, Kind::Wheel, PointerEvent::Device::Mouse, 0, lastPlace));
    case Type::MouseEnter:
        return !event.fromTouch && handle(makePointer(event, Kind::Enter, PointerEvent::Device::Mouse, 0, lastPlace));
    case Type::MouseLeave:
        return !event.fromTouch && handle(makePointer(event, Kind::Leave, PointerEvent::Device::Mouse, 0, lastPlace));
    case Type::TouchBegan:
    case Type::TouchMoved:
    case Type::TouchEnded:
    case Type::TouchCancelled:
        return handleTouches(event);
    default:
        return false;
    }
}

// Every finger that the event moves is a pointer of its own, in the order of the event.
bool InputRouter::handleTouches(const platform::Event& event) {
    using Type = platform::Event::Type;
    using Kind = PointerEvent::Kind;
    Kind kind = Kind::Move;
    if (event.type == Type::TouchBegan) {
        kind = Kind::Down;
    } else if (event.type == Type::TouchEnded) {
        kind = Kind::Up;
    } else if (event.type == Type::TouchCancelled) {
        kind = Kind::Cancel;
    }

    bool taken = false;
    for (const platform::TouchPoint& touch : std::span(event.touches.data(), event.touchCount)) {
        if (touch.changed) {
            taken = handle(makeTouch(event, kind, touch)) || taken;
        }
    }

    return taken;
}

bool InputRouter::handle(const PointerEvent& event) {
    using Kind = PointerEvent::Kind;
    if (event.device == PointerEvent::Device::Mouse || event.hovering) {
        if (event.kind == Kind::Leave) {
            mousePosition.reset();
        } else {
            mousePosition = event.position;
            mouseFramebufferPosition = event.framebufferPosition;
        }
    }

    const auto matches = [&event](const PointerPress& press) { return press.device == event.device && press.id == event.id; };
    const auto pressed = std::ranges::find_if(pointers, matches);

    // Another button of a pointer that a layer holds goes to that layer, which keeps the pointer until the first button goes up.
    const bool joined = pressed != pointers.end() && pressed->holder != 0 && pressed->button != event.button;
    if (joined && (event.kind == Kind::Down || event.kind == Kind::Up)) {
        return routeHeld(pressed->holder, event);
    }

    if (event.kind == Kind::Down) {
        std::erase_if(pointers, matches);
        PointerEvent cancel = event;
        cancel.kind = Kind::Cancel;
        const std::uint64_t holder = routePress(event, cancel);
        const Layer* taker = holder != 0 ? layers.find(holder) : nullptr;
        const bool used = event.isOnScreen() && taker != nullptr && taker->isUsingPress(event);
        pointers.push_back({.device = event.device, .id = event.id, .button = event.button, .holder = holder, .used = used, .latest = event});
        return holder != 0;
    }

    if (pressed != pointers.end()) {
        const std::uint64_t holder = pressed->holder;
        pressed->latest = event;
        if (event.kind == Kind::Up || event.kind == Kind::Cancel) {
            if (event.isOnScreen()) {
                liftedTouches.push_back(*pressed);
            }

            pointers.erase(pressed);
        }

        return routeHeld(holder, event);
    }

    if (event.kind == Kind::Leave) {
        routeAll(event);
        std::erase_if(hovers, [&event](const Hover& hover) { return hover.device == event.device && hover.id == event.id; });
        return false;
    }

    const std::uint64_t holder = routeLoose(event);
    if (event.kind == Kind::Move && isHovering(event.device)) {
        follow(event, holder);
    }

    return holder != 0;
}

bool InputRouter::handle(const KeyEvent& event) {
    const auto pressed = std::ranges::find(keys, event.key, &KeyPress::key);
    if (event.down && !event.repeat) {
        if (pressed != keys.end()) {
            keys.erase(pressed);
        }

        KeyEvent cancel = event;
        cancel.down = false;
        cancel.cancelled = true;
        const std::uint64_t holder = routePress(event, cancel);
        keys.push_back({.key = event.key, .holder = holder});
        return holder != 0;
    }

    if (pressed == keys.end()) {
        return routeLoose(event) != 0;
    }

    const std::uint64_t holder = pressed->holder;
    if (!event.down) {
        keys.erase(pressed);
    }

    return routeHeld(holder, event);
}

bool InputRouter::handle(const TextEvent& event) {
    return routeLoose(event) != 0;
}

bool InputRouter::handle(const ActionEvent& event) {
    const auto index = static_cast<std::size_t>(event.action);
    if (event.down) {
        ActionEvent cancel = event;
        cancel.down = false;
        cancel.cancelled = true;
        actionsDown[index] = true;
        actionHolders[index] = routePress(event, cancel);
        return actionHolders[index] != 0;
    }

    if (!actionsDown[index]) {
        return routeLoose(event) != 0;
    }

    const std::uint64_t holder = std::exchange(actionHolders[index], 0);
    actionsDown[index] = false;
    return routeHeld(holder, event);
}

void InputRouter::handleActions(const NavigationInput& navigation) {
    for (std::size_t index = 0; index < NavigationInput::kActionCount; ++index) {
        const auto action = static_cast<NavigationInput::Action>(index);
        const bool down = navigation.isDown(action);
        const bool again = actionsDown[index] && navigation.isPressed(action);
        if (again) {
            static_cast<void>(handle(ActionEvent{.action = action, .down = false}));
        }

        if (down != actionsDown[index]) {
            static_cast<void>(handle(ActionEvent{.action = action, .down = down}));
        }
    }
}

const Layer* InputRouter::getActionHolder(NavigationInput::Action action) const noexcept {
    const std::uint64_t holder = actionHolders[static_cast<std::size_t>(action)];
    return holder != 0 ? layers.find(holder) : nullptr;
}

bool InputRouter::deliver(Layer& layer, const PointerEvent& event) {
    return layer.handlePointer(event);
}

bool InputRouter::deliver(Layer& layer, const KeyEvent& event) {
    return layer.handleKey(event);
}

bool InputRouter::deliver(Layer& layer, const TextEvent& event) {
    return layer.handleText(event);
}

bool InputRouter::deliver(Layer& layer, const ActionEvent& event) {
    return layer.handleAction(event);
}

void InputRouter::snapshot() {
    walking.clear();
    for (const LayerStack::Entry& entry : layers.getLayers() | std::views::reverse) {
        if (!entry.lifetime.isEnded()) {
            walking.push_back(entry);
        }
    }
}

template <typename Event> bool InputRouter::hear(const LayerStack::Entry& entry, const Event& event) const {
    return layers.find(entry.serial) != nullptr && deliver(*entry.layer, event);
}

template <typename Event> std::uint64_t InputRouter::routePress(const Event& event, const Event& cancel) {
    snapshot();
    const auto taker = std::ranges::find_if(walking, [this, &event](const LayerStack::Entry& entry) { return hear(entry, event); });
    if (taker == walking.end()) {
        walking.clear();
        return 0;
    }

    const std::uint64_t holder = taker->serial;
    for (const LayerStack::Entry& above : std::ranges::subrange(walking.begin(), taker)) {
        static_cast<void>(hear(above, cancel));
    }

    walking.clear();
    return holder;
}

template <typename Event> bool InputRouter::routeHeld(std::uint64_t holder, const Event& event) {
    if (holder == 0) {
        routeAll(event);
        return false;
    }

    Layer* layer = layers.find(holder);
    if (layer == nullptr) {
        return false;
    }

    static_cast<void>(deliver(*layer, event));
    return true;
}

template <typename Event> std::uint64_t InputRouter::routeLoose(const Event& event) {
    snapshot();
    const auto taker = std::ranges::find_if(walking, [this, &event](const LayerStack::Entry& entry) { return hear(entry, event); });
    const std::uint64_t holder = taker != walking.end() ? taker->serial : 0;
    walking.clear();
    return holder;
}

template <typename Event> void InputRouter::routeAll(const Event& event) {
    snapshot();
    for (const LayerStack::Entry& entry : walking) {
        static_cast<void>(hear(entry, event));
    }

    walking.clear();
}

// Every layer above the one that took the move heard it, so only a layer below it that had the pointer misses it.
void InputRouter::follow(const PointerEvent& event, std::uint64_t holder) {
    auto found = std::ranges::find_if(hovers, [&event](const Hover& hover) { return hover.device == event.device && hover.id == event.id; });
    if (found == hovers.end()) {
        found = hovers.insert(hovers.end(), Hover{.device = event.device, .id = event.id});
    }

    const std::uint64_t previous = std::exchange(found->holder, holder);
    if (previous == 0 || previous == holder || holder == 0 || !isAbove(holder, previous)) {
        return;
    }

    Layer* left = layers.find(previous);
    if (left == nullptr) {
        return;
    }

    PointerEvent leave = event;
    leave.kind = PointerEvent::Kind::Leave;
    static_cast<void>(left->handlePointer(leave));
}

bool InputRouter::isAbove(std::uint64_t upper, std::uint64_t lower) const noexcept {
    const std::span<const LayerStack::Entry> stack = layers.getLayers();
    const auto upperAt = std::ranges::find(stack, upper, &LayerStack::Entry::serial);
    const auto lowerAt = std::ranges::find(stack, lower, &LayerStack::Entry::serial);
    return upperAt != stack.end() && lowerAt != stack.end() && upperAt > lowerAt;
}

bool InputRouter::isCovering(math::Vec2 point) const {
    const std::span<const LayerStack::Entry> stack = layers.getLayers();
    return std::ranges::any_of(stack, [point](const LayerStack::Entry& entry) { return !entry.lifetime.isEnded() && entry.layer->hitTest(point); });
}

bool InputRouter::isUsingPointer() const {
    return std::ranges::any_of(layers.getLayers(), [this](const LayerStack::Entry& entry) { return !entry.lifetime.isEnded() && entry.layer->isUsingPointer(isHoldingMouse(entry)); });
}

bool InputRouter::isUsingWheel() const {
    return std::ranges::any_of(layers.getLayers(), [this](const LayerStack::Entry& entry) { return !entry.lifetime.isEnded() && entry.layer->isUsingWheel(isHoldingMouse(entry)); });
}

bool InputRouter::isHoldingMouse(const LayerStack::Entry& entry) const {
    const bool pressed = std::ranges::any_of(pointers, [&entry](const PointerPress& press) { return press.device == PointerEvent::Device::Mouse && press.holder == entry.serial; });
    return pressed || (mousePosition && entry.layer->hitTest(*mousePosition));
}

// A finger that is still down answers before a finger of the same id that lifted in the frame, as a platform may give a new finger the id of one that lifted.
bool InputRouter::isUsingPointer(std::uint64_t touchId) const {
    const auto matches = [touchId](const PointerPress& press) { return press.device != PointerEvent::Device::Mouse && press.id == touchId; };
    const PointerPress* press = nullptr;
    if (const auto down = std::ranges::find_if(pointers, matches); down != pointers.end()) {
        press = &*down;
    } else if (const auto lifted = std::ranges::find_if(liftedTouches, matches); lifted != liftedTouches.end()) {
        press = &*lifted;
    }

    return press != nullptr && press->used && layers.find(press->holder) != nullptr;
}

bool InputRouter::isUsingKeyboard() const {
    for (const LayerStack::Entry& entry : layers.getLayers()) {
        if (entry.lifetime.isEnded()) {
            continue;
        }

        const bool held = std::ranges::find(keys, entry.serial, &KeyPress::holder) != keys.end();
        if (entry.layer->isUsingKeyboard(held)) {
            return true;
        }
    }
    return false;
}

void InputRouter::reset() noexcept {
    queued.clear();
    queuedCancel.reset();
    handling.clear();
    walking.clear();
    pointers.clear();
    liftedTouches.clear();
    keys.clear();
    hovers.clear();
    actionHolders.fill(0);
    actionsDown.fill(false);
    mousePosition.reset();
}

} // namespace haylen::ui
