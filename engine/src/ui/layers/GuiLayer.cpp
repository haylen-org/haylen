#include "haylen/ui/layers/GuiLayer.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/DisplayList.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/input/InputContext.hpp"
#include "haylen/ui/input/InputRouter.hpp"
#include "ui/ScrollArbiter.hpp"
#include "ui/editing/TextSession.hpp"

namespace haylen::ui {

GuiLayer::GuiLayer(Backend& uiBackend, FocusNavigator& focusNavigator) : backend(uiBackend), focus(focusNavigator) {
    decisions.reserve(kKeptDecisions);
}

// A layer of an order above this one, or of the same order added after it, lies above it, and the actions that it or a node of this layer holds never reach the navigation of the UI.
void GuiLayer::beginFrame(float deltaSeconds, const graphics::Viewport& viewport, const input::Input& input, const NavigationInput& navigation, const InputRouter& router) {
    for (std::size_t index = 0; index < NavigationInput::kActionCount; ++index) {
        withheld.set(index, isActionTaken(static_cast<NavigationInput::Action>(index), router));
    }

    // A field that the app focuses as it hears a submit starts editing one frame after the one that it follows.
    if (leaving && framesSinceLeaving > 0 && (backend.isEditingText() || framesSinceLeaving > 1)) {
        handTypedAhead();
    }

    backend.beginFrame(deltaSeconds, viewport, input, navigation, withheld);
    takenKeys.reset();
    if (leaving && !backend.getKeys().hasWaitingPresses()) {
        ++framesSinceLeaving;
    }
}

bool GuiLayer::isActionTaken(NavigationInput::Action action, const InputRouter& router) const {
    const Layer* holder = router.getActionHolder(action);
    const bool heldAbove = holder != nullptr && holder != this && holder != front && holder->getOrder() >= getOrder();
    return heldAbove || !actionHolders[static_cast<std::size_t>(action)].isEmpty();
}

void GuiLayer::configure(float pointsPerUnit, const Settings& value) noexcept {
    settings = value;
    arena.setPointsPerUnit(pointsPerUnit);
    arena.setSlop(settings.slopPoints);
    arena.setLongPressDuration(settings.longPressDuration);
}

void GuiLayer::beginShowing() noexcept {
    shown.clear();
}

void GuiLayer::show(const std::shared_ptr<Gui>& gui, const std::optional<math::Rect2D>& clip, bool inert) {
    shown.push_back({.gui = gui, .clip = clip, .inert = inert});
}

void GuiLayer::showRegion(const std::shared_ptr<PointerRegion>& region, const math::Rect2D& area, std::optional<Panes::Id> pane) {
    shown.push_back({.region = region, .area = area, .pane = pane});
}

void GuiLayer::showEdge(const std::shared_ptr<PointerRegion>& region, const math::Rect2D& area, std::optional<Panes::Id> pane, bool overPlay) {
    shown.push_back({.region = region, .area = area, .pane = pane, .edge = true, .overPlay = overPlay});
}

bool GuiLayer::Target::isSame(const Target& other) const noexcept {
    const bool sameGui = !gui.owner_before(other.gui) && !other.gui.owner_before(gui);
    const bool sameRegion = !region.owner_before(other.region) && !other.region.owner_before(region);
    return node == other.node && sameGui && sameRegion;
}

// A node that stopped drawing, because it or its GUI hid, or a region that was not shown, hears that its pointer was cancelled and holds it no longer, so a hidden control never keeps a finger.
void GuiLayer::endShowing(std::uint64_t frame) {
    for (Press& record : presses) {
        if (!record.active) {
            continue;
        }

        const PointerEvent cancel{.id = record.id, .kind = PointerEvent::Kind::Cancel, .device = record.device};
        for (Target* target : {&record.holder, &record.pressed}) {
            if (target->isEmpty() || isShown(*target, frame)) {
                continue;
            }

            static_cast<void>(deliver(*target, cancel));
            *target = {};
        }

        record.slides = record.slides && !record.holder.isEmpty();
    }

    // A key or an action that a hidden node held is cancelled for it, and the keys and actions read as up until they are released.
    for (std::size_t index = 0; index < keyHolders.size(); ++index) {
        if (keyHolders[index].isEmpty() || isShown(keyHolders[index], frame)) {
            continue;
        }

        const KeyEvent cancel{.key = static_cast<input::Key>(index), .down = false, .cancelled = true};
        static_cast<void>(handleKey(cancel));
    }

    for (std::size_t index = 0; index < actionHolders.size(); ++index) {
        if (actionHolders[index].isEmpty() || isShown(actionHolders[index], frame)) {
            continue;
        }

        const ActionEvent cancel{.action = static_cast<NavigationInput::Action>(index), .down = false, .cancelled = true};
        static_cast<void>(handleAction(cancel));
    }
}

bool GuiLayer::isShown(const Target& target, std::uint64_t frame) const {
    if (!target.region.expired()) {
        return std::ranges::any_of(shown, [&target](const Shown& place) { return !place.region.owner_before(target.region) && !target.region.owner_before(place.region); });
    }

    const std::shared_ptr<Gui> gui = target.gui.lock();
    const Component* node = gui ? gui->findNode(target.node) : nullptr;
    return node != nullptr && node->getDrawnFrame() == frame;
}

void GuiLayer::advance(double seconds) {
    clock = seconds;
    arena.advance(seconds);
    collectDecisions(seconds);
    tellRests();
}

bool GuiLayer::hearsLongPress(const Target& target) {
    const std::shared_ptr<Gui> gui = target.gui.lock();
    const Component* node = gui ? gui->findNode(target.node) : nullptr;
    return node != nullptr && node->isListening(Component::Notice::LongPress);
}

bool GuiLayer::awaitsRest(const Press& record) const {
    return record.active && !record.holder.isEmpty() && !record.rested && !record.travelled && record.button == input::MouseButton::Left && hearsLongPress(record.holder);
}

void GuiLayer::tellRests() {
    for (Press& record : presses) {
        if (awaitsRest(record) && clock - record.started >= static_cast<double>(settings.longPressDuration)) {
            record.rested = true;
            rest(record.holder);
        }
    }
}

int GuiLayer::countPress(const PointerEvent& down) {
    input::PressCounter& counter = counters[static_cast<std::size_t>(down.device)][static_cast<std::size_t>(down.button)];
    return counter.press(down.time, down.position, backend.getPointer().getPressSeries().get(down.isFingerLike()));
}

bool GuiLayer::isPressing() const noexcept {
    return std::ranges::any_of(presses, [](const Press& record) { return record.active && (!record.holder.isEmpty() || !record.pressed.isEmpty()); });
}

// The pointer of the frame lies over the targets that the hit test finds under it, which the nodes read while they draw, so a node knows it is under the pointer from what the person saw.
void GuiLayer::trackPointer(const std::optional<math::Vec2>& position, bool touch) {
    for (std::size_t index = 0; index < trackedCount; ++index) {
        setOver(tracked[index], false);
    }

    trackedCount = position ? findPath(*position, tracked, touch) : 0;
    trackedTouch = touch;
    for (std::size_t index = 0; index < trackedCount; ++index) {
        setOver(tracked[index], true);
    }

    hoverAgain(position);
}

std::size_t GuiLayer::countShared(const Hover& record, std::span<const Target> under) noexcept {
    std::size_t shared = 0;
    while (shared < under.size() && shared < record.depth && under[under.size() - 1 - shared].isSame(record.path[record.depth - 1 - shared])) {
        ++shared;
    }

    return shared;
}

// A press keeps the hover as it is until it ends. A finger that touched last leaves the mouse where it was, so the layer looks under that place itself.
void GuiLayer::hoverAgain(const std::optional<math::Vec2>& position) {
    const auto latest = std::ranges::max_element(hovers, {}, [](const Hover& record) { return record.active ? record.last.time : -1.0; });
    if (!latest->active || std::ranges::any_of(presses, &Press::active)) {
        awaitedCount = 0;
        return;
    }

    const bool resting = position && !trackedTouch && !backend.isSettling();
    if (resting) {
        latest->last.position = *position;
    }

    PointerEvent event = latest->last;
    event.time = clock;
    const std::span<const Target> under = resting ? std::span<const Target>(tracked).first(trackedCount) : std::span<const Target>(path).first(findPath(event.position, path, false));
    const std::size_t shared = countShared(*latest, under);
    const bool left = shared < latest->depth || (latest->depth > 0 && latest->path[0].part != 0);
    const bool reached = shared < under.size() || (!under.empty() && under[0].part != 0);
    const bool same = shared == latest->depth && shared == under.size() && (under.empty() || under[0].part == latest->path[0].part);
    if (same) {
        awaitedCount = 0;
        return;
    }

    if (!pointing || !reached) {
        awaitedCount = 0;
    } else if (!isAwaited(under)) {
        std::ranges::copy(under, awaited.begin());
        awaitedCount = under.size();
        awaitedSince = clock;
    } else if (clock - awaitedSince >= kHoverRest) {
        awaitedCount = 0;
        std::ranges::copy(under, path.begin());
        hover(event, under.size(), keepsPointer(under));
        return;
    }

    if (left) {
        std::ranges::copy(under.last(shared), path.begin());
        path[0].part = 0;
        hover(event, shared, keepsPointer(std::span(path).first(shared)));
    }
}

bool GuiLayer::isAwaited(std::span<const Target> under) const noexcept {
    const std::span<const Target> before = std::span<const Target>(awaited).first(awaitedCount);
    return !under.empty() && under[0].part == awaited[0].part && std::ranges::equal(under, before, [](const Target& first, const Target& second) { return first.isSame(second); });
}

// The mouse that hovers what the GUIs drew is the UI's unless it lies on a play area, and so is the mouse whose press a node holds, while a press on a surface that no node holds leaves the mouse to the game once it moves off the GUIs.
bool GuiLayer::isUsingPointer(bool) const {
    // clang-format off
    const auto holds = [](const Press& record) {
        const bool held = !record.pressed.isEmpty() || !record.holder.isEmpty();
        return record.active && record.device == PointerEvent::Device::Mouse && (record.native || (held && !record.appPress));
    };
    // clang-format on
    const bool hovering = !trackedTouch && trackedCount > 0 && !isPlayArea(tracked[0]);
    return hovering || std::ranges::any_of(presses, holds);
}

// A press that a node holds is the UI's, unless a play area holds it, which keeps it the app's.
bool GuiLayer::isUsingPress(const PointerEvent& down) const {
    const auto holds = [this, &down](const Press& record) { return record.active && record.device == down.device && record.id == down.id && isUsingPress(record); };
    return std::ranges::any_of(presses, holds);
}

bool GuiLayer::isUsingPress(const Press& record) const {
    if (record.native) {
        return true;
    }

    return record.taken && !record.appPress;
}

bool GuiLayer::isPlayArea(const Target& target) const {
    return getInterest(target, {}).appPress;
}

bool GuiLayer::keepsPointer(std::span<const Target> targets) const {
    return !targets.empty() && !(playAreasOpen && isPlayArea(targets.front()));
}

bool GuiLayer::hitTest(math::Vec2 point) const {
    std::array<Target, Gui::kMaxDepth> found{};
    const std::size_t depth = findPath(point, found, false);
    return keepsPointer(std::span(found).first(depth));
}

// A field that edits keeps the keyboard, so the keys that no node takes stay with the UI meanwhile.
bool GuiLayer::isUsingKeyboard(bool held) const {
    return held || backend.isEditingText();
}

bool GuiLayer::isAnimating() const {
    return arena.isWaiting() || std::ranges::any_of(presses, [this](const Press& record) { return awaitsRest(record); }) || awaitedCount > 0 || leaving || backend.isSettling();
}

void GuiLayer::reset() noexcept {
    arena.reset();
    shown.clear();
    presses.fill(Press{});
    hovers.fill(Hover{});
    keyHolders.fill(Target{});
    actionHolders.fill(Target{});
    heldKeys.reset();
    takenKeys.reset();
    typedAhead.clear();
    leaving = false;
    framesSinceLeaving = 0;
    tracked.fill(Target{});
    trackedCount = 0;
    awaitedCount = 0;
    pointing = false;
    decisions.clear();
}

GuiLayer::Focused GuiLayer::findFocused() const {
    const Gui* focusedGui = focus.getFocusedGui();
    const NodeHandle handle = focus.getFocusedNode();
    if (focusedGui == nullptr || handle.isNull()) {
        return {};
    }

    for (const Shown& entry : shown) {
        std::shared_ptr<Gui> gui = entry.gui.lock();
        if (gui.get() != focusedGui || entry.inert) {
            continue;
        }

        Component* node = gui->findNode(handle);
        return node != nullptr ? Focused{.gui = std::move(gui), .node = node} : Focused{};
    }

    return {};
}

// A control that edits, such as a text field or a slider that a finger drags, keeps the keyboard and the actions, so only the node with the focus hears a new press meanwhile and the nodes around it hear none.
GuiLayer::Focused GuiLayer::findListening() const {
    Focused focused = findFocused();
    focused.alone = focus.isEditing();
    return focused;
}

bool GuiLayer::handleKey(const KeyEvent& event) {
    if (!isLeavingField()) {
        handTypedAhead();
        return hearKey(event);
    }

    // The navigation reads the key as up while it waits, as it reads every key that a node holds.
    if (const auto index = static_cast<std::size_t>(event.key); event.down && index < heldKeys.size()) {
        heldKeys.set(index);
    }

    typedAhead.emplace_back(event);
    return true;
}

bool GuiLayer::handleText(const TextEvent& event) {
    if (!isLeavingField()) {
        handTypedAhead();
        return hearText(event);
    }

    typedAhead.emplace_back(event);
    return true;
}

void GuiLayer::leaveField() noexcept {
    leaving = true;
    framesSinceLeaving = 0;
}

void GuiLayer::handTypedAhead() {
    if (!leaving) {
        return;
    }

    leaving = false;
    framesSinceLeaving = 0;
    const std::vector<std::variant<KeyEvent, TextEvent>> typed = std::exchange(typedAhead, {});
    for (const std::variant<KeyEvent, TextEvent>& event : typed) {
        if (const KeyEvent* key = std::get_if<KeyEvent>(&event)) {
            static_cast<void>(handleKey(*key));
        } else {
            static_cast<void>(handleText(std::get<TextEvent>(event)));
        }
    }
}

bool GuiLayer::hearKey(const KeyEvent& event) {
    pointing = pointing && !event.down;
    const auto index = static_cast<std::size_t>(event.key);
    if (index >= keyHolders.size()) {
        return false;
    }

    const platform::System& system = backend.getSystem();
    const auto take = [&event, &system](Component& node, InputContext& input) { return node.handleKey(input, event) || node.takeNamedKey(input, event) || node.takeClipboardKey(input, event, system); };
    const bool taken = route(keyHolders[index], event.down && !event.repeat, !event.down, take);
    heldKeys.set(index, !keyHolders[index].isEmpty());
    takenKeys.set(index, takenKeys.test(index) || heldKeys.test(index));
    if (backend.getTextSession().isLeftBy(event)) {
        leaveField();
    }

    if (taken) {
        return true;
    }

    backend.handleKey(event);
    return backend.isEditingText();
}

// Text goes to the first node from the focus out that takes it and is held by no node, since every character stands alone.
bool GuiLayer::hearText(const TextEvent& event) {
    TextSession& session = backend.getTextSession();
    const std::u32string late = event.kind == TextEvent::Kind::Edit ? session.takeLateTyping(event.edit) : std::u32string();
    for (const char32_t character : late) {
        static_cast<void>(hearText({.character = character, .posted = true}));
    }

    if (session.isLeftBy(event)) {
        leaveField();
    }

    const Focused focused = findListening();
    if (focused.node != nullptr && hearText(focused, event)) {
        return true;
    }

    if (backend.handleText(event)) {
        focus.tabFrom(0, event.action == platform::TextInput::Action::Previous);
    }

    return backend.isEditingText();
}

bool GuiLayer::hearText(const Focused& focused, const TextEvent& event) {
    const Gui::InputScope hearing(*focused.gui);
    for (Component* node = focused.node; node != nullptr; node = focused.alone ? nullptr : node->getAround()) {
        InputContext input(*focused.gui);
        if (node->getCommon().enabled && node->handleText(input, event)) {
            return true;
        }
    }

    return false;
}

bool GuiLayer::handleAction(const ActionEvent& event) {
    pointing = pointing && !event.down;
    const auto take = [&event](Component& node, InputContext& input) { return node.handleAction(input, event) || node.takeNamedAction(input, event); };
    if (route(actionHolders[static_cast<std::size_t>(event.action)], event.down, !event.down, take)) {
        return true;
    }

    // The backend reads the actions as the state of the navigation at the start of its frame, so only the presses that the UI answers stay with the layer.
    return event.down && actionAnswer && actionAnswer(event.action);
}

bool GuiLayer::route(Target& holder, bool press, bool release, core::FunctionRef<bool(Component&, InputContext&)> take) {
    if (!press) {
        const Target held = release ? std::exchange(holder, Target{}) : holder;
        const std::shared_ptr<Gui> gui = held.gui.lock();
        Component* node = gui ? gui->findNode(held.node) : nullptr;
        if (node == nullptr) {
            holder = {};
            return false;
        }

        const Gui::InputScope hearing(*gui);
        InputContext input(*gui);
        static_cast<void>(take(*node, input));
        return true;
    }

    holder = {};
    const Focused focused = findListening();
    if (focused.node == nullptr) {
        return false;
    }

    const Gui::InputScope hearing(*focused.gui);
    for (Component* node = focused.node; node != nullptr; node = focused.alone ? nullptr : node->getAround()) {
        InputContext input(*focused.gui);
        const NodeHandle handle = node->getHandle();
        if (node->getCommon().enabled && take(*node, input)) {
            holder = {.gui = focused.gui, .node = handle};
            return true;
        }
    }

    return false;
}

bool GuiLayer::handlePointer(const PointerEvent& event) {
    pointing = event.device != PointerEvent::Device::Touch;
    switch (event.kind) {
    case PointerEvent::Kind::Down:
        return press(event);
    case PointerEvent::Kind::Move:
        return move(event);
    case PointerEvent::Kind::Up:
    case PointerEvent::Kind::Cancel:
        return end(event);
    case PointerEvent::Kind::Wheel:
        return wheel(event);
    case PointerEvent::Kind::Enter:
        return passOn(event);
    case PointerEvent::Kind::Leave:
        break;
    }

    // A pointer that leaves leaves the nodes it hovered and the pointer of the UI.
    if (Hover* record = findHover(event.device, event.id)) {
        leaveHover(*record, event);
    }

    return passOn(event);
}

// What the GUIs and regions show lies from the bottom, so the topmost one that a point reaches in the pane under it is the one the person saw there. A GUI without input, such as one under a presentation, lets the pointer through, and a region that a GUI lies on, such as the surface of a sheet, takes the points where no node of that GUI takes the pointer. Only the nodes in the pane under the point hold it, so the nodes around a control whose popup the point lies on, such as the list that holds a combo box, never take the pointer from the popup, and while an overlay is open no pane but an overlay takes it.
// A finger that lands beside a small control presses the nearest one, unless what it landed on takes the press itself.
std::size_t GuiLayer::findPath(math::Vec2 point, std::span<Target> found, bool finger) const {
    const std::optional<Panes::Id> pane = findReachedPane(point);
    if (!pane) {
        return 0;
    }

    std::shared_ptr<Gui> nearGui;
    std::size_t nearEntry = 0;
    for (const Shown& place : shown | std::views::reverse) {
        if (place.inert || place.edge || (place.clip && !place.clip->contains(point))) {
            continue;
        }

        if (const std::shared_ptr<PointerRegion> region = place.region.lock()) {
            if (place.pane == pane && place.area.contains(point)) {
                found[0] = {.region = region, .part = PointerRegion::kWhole};
                return 1;
            }

            continue;
        }

        const std::shared_ptr<Gui> gui = place.gui.lock();
        if (!gui) {
            continue;
        }

        const DisplayList& list = gui->getDisplayList();
        const std::optional<std::size_t> hit = list.hitTest(point, pane);
        const auto taking = [this, &gui](const DisplayList::Entry& entry) { return takesPresses(gui, entry); };
        if (finger && nearGui == nullptr) {
            if (const std::optional<std::size_t> near = list.findNear(point, pane, hit, settings.touchTarget, taking)) {
                nearGui = gui;
                nearEntry = *near;
            }
        }

        if (!hit) {
            continue;
        }

        const bool yields = nearGui != nullptr && (nearGui == gui || !taking(list.getEntries()[*hit]));
        if (const std::size_t count = yields ? writePath(nearGui, nearEntry, found) : writePath(gui, *hit, found); count > 0) {
            return count;
        }
    }

    return nearGui != nullptr ? writePath(nearGui, nearEntry, found) : 0;
}

std::size_t GuiLayer::writePath(const std::shared_ptr<Gui>& gui, std::size_t entry, std::span<Target> found) {
    const std::span<const DisplayList::Entry> entries = gui->getDisplayList().getEntries();
    const std::optional<Panes::Id> pane = entries[entry].pane;
    std::size_t count = 0;
    for (auto index = static_cast<std::int32_t>(entry); index != DisplayList::kNone && count < found.size(); index = entries[static_cast<std::size_t>(index)].parent) {
        const DisplayList::Entry& drawn = entries[static_cast<std::size_t>(index)];
        if (drawn.node.isNull() || drawn.pane != pane || (count > 0 && found[count - 1].node == drawn.node)) {
            continue;
        }

        found[count++] = {.gui = gui, .node = drawn.node, .part = drawn.part, .claims = drawn.claims, .enabled = drawn.enabled};
    }

    return count;
}

bool GuiLayer::takesPresses(const std::shared_ptr<Gui>& gui, const DisplayList::Entry& entry) const {
    if (entry.coverage != PointerCoverage::Take || !entry.enabled) {
        return false;
    }

    const GestureInterest interest = getInterest({.gui = gui, .node = entry.node, .part = entry.part, .claims = entry.claims}, {.device = PointerEvent::Device::Touch});
    return !interest.appPress && (interest.tap || interest.claim);
}

std::optional<Panes::Id> GuiLayer::findReachedPane(math::Vec2 point) const {
    const std::optional<Panes::Id> pane = backend.findPointerPane(point);
    const OverlayCollector& overlays = focus.getOverlays();
    const bool covered = pane && !overlays.isEmpty() && !overlays.isOverlayPane(*backend.findPointerBase(point));
    return covered ? std::nullopt : pane;
}

// A node that lets the pointer through, such as a column, still takes the files over it, while a node that takes the pointer hides what lies under it and leaves the files to the nodes around it.
GuiLayer::FileTarget GuiLayer::findFileTarget(math::Vec2 point) const {
    const std::optional<Panes::Id> pane = findReachedPane(point);
    if (!pane) {
        return {};
    }

    for (const Shown& entry : shown | std::views::reverse) {
        if (entry.inert || (entry.clip && !entry.clip->contains(point))) {
            continue;
        }

        if (entry.edge) {
            continue;
        }

        if (!entry.region.expired()) {
            if (entry.pane == pane && entry.area.contains(point)) {
                return {};
            }

            continue;
        }

        const std::shared_ptr<Gui> gui = entry.gui.lock();
        if (!gui) {
            continue;
        }

        // clang-format off
        const auto findTaker = [&gui](const DisplayList::Entry& drawn) {
            Component* node = drawn.enabled ? gui->findNode(drawn.node) : nullptr;
            return node != nullptr && node->isListening(Component::Notice::FilesDrop) ? node : nullptr;
        };
        // clang-format on
        const DisplayList& list = gui->getDisplayList();
        const std::optional<std::size_t> hit = list.findCovering(point, pane, [&findTaker](const DisplayList::Entry& drawn) { return findTaker(drawn) != nullptr; });
        if (!hit) {
            continue;
        }

        const std::span<const DisplayList::Entry> entries = list.getEntries();
        for (auto index = static_cast<std::int32_t>(*hit); index != DisplayList::kNone; index = entries[static_cast<std::size_t>(index)].parent) {
            if (Component* node = findTaker(entries[static_cast<std::size_t>(index)])) {
                return {.gui = gui, .node = node};
            }
        }

        return {};
    }

    return {};
}

bool GuiLayer::isOverOverlay(math::Vec2 point) const {
    const std::optional<Panes::Id> pane = backend.findPointerPane(point);
    const std::optional<Panes::Id> base = backend.findPointerBase(point);
    return pane != base && focus.getOverlays().isOverlayPane(*base);
}

GuiLayer::Press* GuiLayer::findPress(PointerEvent::Device device, std::uint64_t id) noexcept {
    const auto found = std::ranges::find_if(presses, [device, id](const Press& record) { return record.active && record.device == device && record.id == id; });
    return found != presses.end() ? &*found : nullptr;
}

GuiLayer::Hover* GuiLayer::findHover(PointerEvent::Device device, std::uint64_t id) noexcept {
    const auto found = std::ranges::find_if(hovers, [device, id](const Hover& record) { return record.active && record.device == device && record.id == id; });
    return found != hovers.end() ? &*found : nullptr;
}

// Parts are the innermost entries of their nodes and a region is a part of its own, so only the innermost target under the point can lie on a part.
std::uint32_t GuiLayer::findPart(const Target& target, math::Vec2 point, bool finger) {
    const std::size_t depth = findPath(point, path, finger);
    return depth > 0 && path[0].isSame(target) ? path[0].part : 0;
}

GuiLayer::Target GuiLayer::findSlideTarget(const PointerEvent& event) {
    const std::size_t depth = findPath(event.position, path, event.isFingerLike());
    for (std::size_t index = 0; index < depth; ++index) {
        if (path[index].enabled && getInterest(path[index], event).slideIn) {
            return path[index];
        }
    }

    return {};
}

GestureInterest GuiLayer::getInterest(const Target& target, const PointerEvent& down) const {
    if (const std::shared_ptr<PointerRegion> region = target.region.lock()) {
        return region->getInterest();
    }

    const std::shared_ptr<Gui> gui = target.gui.lock();
    const Component* node = gui ? gui->findNode(target.node) : nullptr;
    if (node == nullptr) {
        return {};
    }

    if (target.claims) {
        return {.claim = true};
    }

    GestureInterest interest = node->getGestureInterest(down);
    interest.tap = interest.tap || target.part != 0;

    // A node that hears a pinch holds the press of the first finger, as every view that pinches does.
    if (node->isListeningToPinch()) {
        interest.pinches = true;
        interest.tap = true;
    }

    // A node that hears the keys of the clipboard holds a press, which gives it the focus.
    if (node->isListeningToClipboard() && backend.getPressButton(down) == input::MouseButton::Left) {
        interest.tap = true;
    }

    interest.swipes = node->isListening(Component::Notice::Swipe) && backend.getPressButton(down) == input::MouseButton::Left;

    // A source of drag and drop that hears long presses hears the one that lifts it, so the drag goes on from there.
    if (node->isListening(Component::Notice::LongPress) && backend.getPressButton(down) == input::MouseButton::Left) {
        interest.longPress = interest.longPress || !interest.dragSource;
        interest.dragRests = interest.dragSource;
    }

    return interest;
}

std::size_t GuiLayer::addMembers(const GestureInterest& interest, const Target& target, std::size_t count) {
    using Gesture = GestureArena::Gesture;
    const std::array<std::pair<bool, Gesture>, GestureArena::kGestureCount> wanted{{
        {interest.claim, Gesture::Claim},
        {interest.tap, Gesture::Tap},
        {interest.longPress, Gesture::LongPress},
        {interest.dragSource, Gesture::DragSource},
        {interest.scrollsHorizontally, Gesture::ScrollHorizontal},
        {interest.scrollsVertically, Gesture::ScrollVertical},
        {interest.pansHorizontally, Gesture::PanHorizontal},
        {interest.pansVertically, Gesture::PanVertical},
        {interest.pinches, Gesture::Pinch},
        {interest.swipes, Gesture::Swipe},
    }};

    for (const auto& [wants, gesture] : wanted) {
        if (!wants || count == members.size()) {
            continue;
        }

        const bool scroll = gesture == Gesture::ScrollHorizontal || gesture == Gesture::ScrollVertical;
        const bool pans = gesture == Gesture::PanHorizontal || gesture == Gesture::PanVertical;
        members[count] = {.gesture = gesture, .gliding = scroll && interest.gliding, .rests = gesture == Gesture::DragSource && interest.dragRests, .side = pans ? interest.panSide : 0};
        memberTargets[count] = target;
        ++count;
    }

    return count;
}

// The edges over what the finger pressed, from the top down to the GUI or the region that the path found.
std::size_t GuiLayer::addEdges(const PointerEvent& down, std::size_t depth) {
    if (!down.isFingerLike() || down.button != input::MouseButton::Left) {
        return 0;
    }

    const std::span<const Target> under = std::span<const Target>(path).first(depth);
    const bool play = std::ranges::any_of(under, [this](const Target& target) { return isPlayArea(target); });
    const std::optional<Panes::Id> pane = findReachedPane(down.position);
    std::size_t count = 0;
    for (const Shown& place : shown | std::views::reverse) {
        const std::shared_ptr<PointerRegion> region = place.region.lock();
        if (place.edge && region && place.pane == pane && place.area.contains(down.position) && (place.overPlay || !play)) {
            count = addMembers(region->getInterest(), {.region = region, .part = PointerRegion::kWhole}, count);
        }

        const bool pressedHere = !under.empty() && !place.edge && !place.gui.owner_before(under[0].gui) && !under[0].gui.owner_before(place.gui) && !place.region.owner_before(under[0].region) && !under[0].region.owner_before(place.region);
        if (pressedHere) {
            break;
        }
    }

    return count;
}

// Another button of a pointer that a node holds only reaches the pointer frame, so the node keeps the pointer until the first button goes up. Any other press opens the arena of its pointer with what the targets under it want, from the innermost out, where a node inside a disabled one wants nothing. A target that claims the pointer holds it from now on, and otherwise the innermost target that wants a press hears it go down. Every press that no target claimed reaches the pointer frame of the UI, and the game where the GUIs drew nothing.
bool GuiLayer::press(const PointerEvent& event) {
    Press* found = findPress(event.device, event.id);
    if (found != nullptr && found->isJoinedBy(event)) {
        forward(*found, event);
        return found->taken;
    }

    if (found == nullptr) {
        const auto free = std::ranges::find_if(presses, [](const Press& record) { return !record.active; });
        found = free != presses.end() ? &*free : nullptr;
    }

    if (found == nullptr) {
        return passOn(event);
    }

    // A press outside every open overlay closes them and presses nothing under them, and a press on an overlay closes the overlays that opened above it. The edit menu and the handles of a field in an overlay belong to it wherever they reach.
    Press& record = *found;
    record = Press{.active = true, .device = event.device, .id = event.id, .button = event.button, .clicks = countPress(event), .start = event.position, .position = event.position, .started = event.time, .time = event.time};
    if (!isOverOverlay(event.position) && focus.getOverlays().dismissAt(event.position)) {
        record.taken = true;
        return true;
    }

    if (holdFocused(record, event)) {
        return true;
    }

    // A pen that touches the screen scrolls the areas as a finger does, unless an area under it turns that off, which makes it a precise pointer for the whole press.
    // A finger that lands before a frame showed the fling of the finger before it catches the content too, since the person aimed at what the screen still showed.
    const bool catches = event.isFingerLike() && !flung.isEmpty() && backend.isFlingWaiting();
    const std::size_t depth = findPath(event.position, path, event.isFingerLike());
    std::size_t count = addEdges(event, depth);
    const bool edged = count > 0;
    bool penScrolls = true;
    for (std::size_t index = 0; index < depth; ++index) {
        if (path[index].enabled) {
            GestureInterest interest = getInterest(path[index], event);
            interest.gliding = interest.gliding || (catches && path[index].isSame(flung));
            penScrolls = penScrolls && interest.penScrolls;
            count = addMembers(interest, path[index], count);
        }
    }

    const bool kept = edged || keepsPointer(std::span(path).first(depth));
    if (depth > 0) {
        record.gui = path[0].gui;
    }

    record.precise = event.device == PointerEvent::Device::Pen && event.isOnScreen() && !penScrolls;
    PointerEvent down = withPrecision(event, record);
    down.clicks = record.clicks;
    std::copy_n(memberTargets.begin(), count, record.members.begin());
    record.memberCount = count;
    const auto pinching = std::ranges::find_if(members.begin(), members.begin() + static_cast<std::ptrdiff_t>(count), [](const GestureArena::Member& member) { return member.gesture == GestureArena::Gesture::Pinch; });
    if (pinching != members.begin() + static_cast<std::ptrdiff_t>(count)) {
        record.pinchMember = static_cast<std::size_t>(pinching - members.begin());
    }

    if (startPinch(record, down, count)) {
        collectDecisions(event.time);
        return true;
    }

    backend.getScrollArbiter().setScrollWon(false);
    arena.open(down, std::span(members.data(), count));

    const std::optional<std::size_t> winner = arena.getWinner(event.device, event.id);
    if (winner && members[*winner].gesture == GestureArena::Gesture::Claim) {
        record.taken = true;
        record.native = true;
        record.holder = record.members[*winner];
        record.slides = getInterest(record.holder, event).slideIn;
        if (!deliver(record.holder, down, record.holder.part)) {
            record.holder = {};
            record.slides = false;
        }

        collectDecisions(event.time);
        return true;
    }

    // A finger that catches gliding content presses nothing, and otherwise the press goes down on the innermost member that wants a press.
    if (!winner) {
        const auto pressing = std::ranges::find_if(members.begin(), members.begin() + static_cast<std::ptrdiff_t>(count), [](const GestureArena::Member& member) { return member.gesture == GestureArena::Gesture::Tap || member.gesture == GestureArena::Gesture::LongPress || member.gesture == GestureArena::Gesture::DragSource; });
        if (pressing != members.begin() + static_cast<std::ptrdiff_t>(count)) {
            record.pressed = record.members[static_cast<std::size_t>(pressing - members.begin())];
            record.appPress = isPlayArea(record.pressed);
        }
    }

    down.inScroll = down.isFingerLike() && std::ranges::any_of(std::span(members.data(), count), [](const GestureArena::Member& member) { return member.gesture == GestureArena::Gesture::ScrollHorizontal || member.gesture == GestureArena::Gesture::ScrollVertical; });
    if (!record.pressed.isEmpty() && !deliver(record.pressed, down, record.pressed.part)) {
        record.pressed = {};
    }

    // A press on what the GUIs drew is the UI's alone, while a press elsewhere moves the pointer of the UI and goes on to the game.
    record.taken = kept;
    backend.handlePointer(down);
    collectDecisions(event.time);
    return record.taken;
}

// A node that holds the input claims the pointer before any arena opens, so the press taps nothing, not even the node.
bool GuiLayer::holdFocused(Press& record, const PointerEvent& event) {
    const Focused focused = findFocused();
    if (focused.node == nullptr || !focused.node->holdsInput()) {
        return false;
    }

    record.taken = true;
    record.native = true;
    record.gui = focused.gui;
    record.holder = {.gui = focused.gui, .node = focused.node->getHandle(), .claims = true};
    if (!deliver(record.holder, event, 0)) {
        record.holder = {};
        return true;
    }

    win(record.holder, GestureArena::Gesture::Claim, event.position);
    return true;
}

// A finger that lands on a node that pinches while another finger holds a press on the same node, or on a node inside it whose press no gesture took yet, makes a pinch: the node holds both fingers and wins both arenas, so no other node presses or scrolls with them.
bool GuiLayer::startPinch(Press& record, const PointerEvent& down, std::size_t count) {
    if (down.device != PointerEvent::Device::Touch || !record.pinchMember) {
        return false;
    }

    const Target& target = record.members[*record.pinchMember];
    const Press* partner = nullptr;
    for (const Press& other : presses) {
        const bool finger = other.active && &other != &record && other.device == PointerEvent::Device::Touch;
        if (finger && other.pinchMember && other.members[*other.pinchMember].isSame(target) && (other.holder.isSame(target) || other.pressed.isSame(target) || arena.isUndecided(other.device, other.id))) {
            partner = &other;
            break;
        }
    }

    if (partner == nullptr) {
        return false;
    }

    record.taken = true;
    record.native = true;
    record.holder = target;
    arena.pinch(down, std::span(members.data(), count), *record.pinchMember, partner->id, *partner->pinchMember);
    if (!deliver(record.holder, down, 0)) {
        record.holder = {};
        return true;
    }

    win(record.holder, GestureArena::Gesture::Pinch, down.position);
    return true;
}

// A pointer that moves reaches the pointer frame of the UI, and over what the GUIs drew it is the UI's alone, besides an open play area.
bool GuiLayer::move(const PointerEvent& event) {
    Press* record = findPress(event.device, event.id);
    if (record == nullptr) {
        const std::size_t depth = findPath(event.position, path, event.isFingerLike());
        const bool kept = keepsPointer(std::span(path).first(depth));
        backend.handlePointer(event);
        hover(event, depth, kept);
        if (depth > 0 && takesHoverAndWheel(path[0])) {
            static_cast<void>(deliver(path[0], event, path[0].part));
        }

        return kept;
    }

    const PointerEvent moved = withPrecision(event, *record);
    record->position = moved.position;
    record->time = moved.time;
    record->travelled = record->travelled || (moved.position - record->start).getLengthSquared() >= arena.getSlop() * arena.getSlop();
    counters[static_cast<std::size_t>(record->device)][static_cast<std::size_t>(record->button)].move(moved.position);
    arena.move(moved);
    collectDecisions(moved.time);
    slide(*record, moved);
    if (!record->holder.isEmpty()) {
        if (!deliver(record->holder, moved)) {
            record->holder = {};
            record->slides = false;
        }

        return record->taken;
    }

    if (!record->pressed.isEmpty() && !deliver(record->pressed, moved, findPart(record->pressed, moved.position, moved.isFingerLike()))) {
        record->pressed = {};
    }

    forward(*record, moved);
    return record->taken;
}

PointerEvent GuiLayer::withPrecision(const PointerEvent& event, const Press& record) {
    PointerEvent routed = event;
    routed.precise = record.precise;
    return routed;
}

void GuiLayer::forward(const Press& record, const PointerEvent& event) {
    if (!record.native) {
        backend.handlePointer(event);
    }
}

// The mouse and a pen that let go hover again from where they went up.
bool GuiLayer::end(const PointerEvent& event) {
    Press* record = findPress(event.device, event.id);
    if (record == nullptr) {
        return passOn(event);
    }

    if (event.kind == PointerEvent::Kind::Up && record->isJoinedBy(event)) {
        forward(*record, event);
        return record->taken;
    }

    const PointerEvent lifted = withPrecision(event, *record);
    arena.close(lifted);
    collectDecisions(lifted.time);
    flung = event.kind == PointerEvent::Kind::Up && record->scrolled ? record->members[*record->scrolled] : Target{};
    const bool taken = record->taken;
    if (!record->holder.isEmpty()) {
        static_cast<void>(deliver(record->holder, lifted));
    } else {
        endSwipe(*record, lifted);
        if (!record->pressed.isEmpty()) {
            static_cast<void>(deliver(record->pressed, lifted, findPart(record->pressed, lifted.position, lifted.isFingerLike())));
        }

        forward(*record, lifted);
    }

    *record = Press{};
    if (event.kind == PointerEvent::Kind::Up && event.device != PointerEvent::Device::Touch) {
        const std::size_t depth = findPath(event.position, path, event.isFingerLike());
        hover(event, depth, keepsPointer(std::span(path).first(depth)));
    }

    return taken;
}

// The wheel over what the GUIs drew reaches the innermost node under it when that node takes the wheel, and otherwise the areas that scroll through the pointer frame of the UI alone.
bool GuiLayer::wheel(const PointerEvent& event) {
    const std::size_t depth = findPath(event.position, path, event.isFingerLike());
    if (depth == 0) {
        return passOn(event);
    }

    if (takesHoverAndWheel(path[0])) {
        static_cast<void>(deliver(path[0], event, path[0].part));
        return true;
    }

    backend.handlePointer(event);
    return keepsPointer(std::span(path).first(depth));
}

bool GuiLayer::takesHoverAndWheel(const Target& target) const {
    const std::shared_ptr<Gui> gui = target.gui.lock();
    const Component* node = gui ? gui->findNode(target.node) : nullptr;
    return node != nullptr && target.enabled && node->takesHoverAndWheel();
}

bool GuiLayer::passOn(const PointerEvent& event) {
    backend.handlePointer(event);
    return false;
}

// A pointer that a node claimed stays with it wherever it moves, while a pointer that a node holds as a sliding pointer, or that no node holds, goes to the node under it that takes sliding pointers. A press that slides onto such a node ends.
void GuiLayer::slide(Press& record, const PointerEvent& event) {
    if (!record.holder.isEmpty() && !record.slides) {
        return;
    }

    const Target next = findSlideTarget(event);
    if (next.isSame(record.holder)) {
        return;
    }

    PointerEvent cancel = event;
    cancel.kind = PointerEvent::Kind::Cancel;
    if (!record.holder.isEmpty()) {
        static_cast<void>(deliver(record.holder, cancel));
    }

    record.holder = next;
    record.slides = !next.isEmpty();
    if (next.isEmpty()) {
        return;
    }

    if (!record.pressed.isEmpty()) {
        static_cast<void>(deliver(record.pressed, cancel));
        record.pressed = {};
    }

    forward(record, cancel);
    record.native = true;
    PointerEvent down = event;
    down.kind = PointerEvent::Kind::Down;
    if (!deliver(next, down, next.part)) {
        record.holder = {};
        record.slides = false;
    }
}

// The state of the target hears every event before its node does, so a kind reads the press it handles while it draws.
bool GuiLayer::deliver(const Target& target, const PointerEvent& event, std::uint32_t part) {
    if (const std::shared_ptr<PointerRegion> region = target.region.lock()) {
        region->getState().apply(event, part);
        return true;
    }

    const std::shared_ptr<Gui> gui = target.gui.lock();
    Component* node = gui ? gui->findNode(target.node) : nullptr;
    if (node == nullptr) {
        return false;
    }

    node->getPointerState().apply(event, part);
    const Gui::InputScope hearing(*gui);
    InputContext input(*gui);
    node->handlePointer(input, event);
    return !input.isReleased();
}

math::Vec2 GuiLayer::findDragOrigin(const Press& record) const noexcept {
    const math::Vec2 travel = record.position - record.start;
    const float slop = arena.getSlop();
    return record.start + math::Vec2{std::clamp(travel.x, -slop, slop), std::clamp(travel.y, -slop, slop)};
}

void GuiLayer::win(const Target& target, GestureArena::Gesture gesture, math::Vec2 origin) {
    if (const std::shared_ptr<PointerRegion> region = target.region.lock()) {
        region->getState().win(gesture);
        region->getState().setDragOrigin(origin);
        return;
    }

    const std::shared_ptr<Gui> gui = target.gui.lock();
    if (Component* node = gui ? gui->findNode(target.node) : nullptr) {
        node->getPointerState().win(gesture);
        node->getPointerState().setDragOrigin(origin);
    }
}

bool GuiLayer::takesPress(GestureArena::Gesture gesture) noexcept {
    using Gesture = GestureArena::Gesture;
    return gesture == Gesture::ScrollHorizontal || gesture == Gesture::ScrollVertical || gesture == Gesture::PanHorizontal || gesture == Gesture::PanVertical || gesture == Gesture::Pinch;
}

void GuiLayer::endSwipe(const Press& record, const PointerEvent& lifted) {
    const auto seconds = static_cast<float>(lifted.time - record.started);
    const float distance = (lifted.position - record.start).getLength();
    if (!record.swiping || lifted.kind != PointerEvent::Kind::Up || distance < settings.swipeMinDistance || seconds > settings.swipeMaxDuration) {
        return;
    }

    const std::shared_ptr<Gui> gui = record.pressed.gui.lock();
    if (Component* node = gui ? gui->findNode(record.pressed.node) : nullptr) {
        node->getPointerState().swipe(seconds);
    }
}

void GuiLayer::rest(const Target& target) {
    const std::shared_ptr<Gui> gui = target.gui.lock();
    if (Component* node = gui ? gui->findNode(target.node) : nullptr) {
        node->getPointerState().rest();
    }
}

void GuiLayer::setHoveredPart(const Target& target, std::uint32_t part) {
    if (const std::shared_ptr<PointerRegion> region = target.region.lock()) {
        region->getState().setHoveredPart(part);
        return;
    }

    const std::shared_ptr<Gui> gui = target.gui.lock();
    if (Component* node = gui ? gui->findNode(target.node) : nullptr) {
        node->getPointerState().setHoveredPart(part);
    }
}

void GuiLayer::setOver(const Target& target, bool over) {
    if (const std::shared_ptr<PointerRegion> region = target.region.lock()) {
        region->getState().setOver(over);
        return;
    }

    const std::shared_ptr<Gui> gui = target.gui.lock();
    if (Component* node = gui ? gui->findNode(target.node) : nullptr) {
        node->getPointerState().setOver(over);
    }
}

// The targets the pointer was over and is over share their outer targets, which hear nothing, so the targets it left hear it leave from the innermost out and the targets it reached hear it enter from the outermost in.
void GuiLayer::hover(const PointerEvent& event, std::size_t depth, bool taken) {
    if (event.device == PointerEvent::Device::Touch) {
        return;
    }

    Hover* record = findHover(event.device, event.id);
    if (record == nullptr) {
        const auto free = std::ranges::find_if(hovers, [](const Hover& candidate) { return !candidate.active; });
        if (free == hovers.end()) {
            return;
        }

        record = &*free;
        *record = Hover{.active = true, .device = event.device, .id = event.id};
    }

    record->taken = taken;
    record->last = event;
    const std::size_t shared = countShared(*record, std::span<const Target>(path).first(depth));
    PointerEvent notice = event;
    notice.kind = PointerEvent::Kind::Leave;
    for (std::size_t index = 0; index + shared < record->depth; ++index) {
        static_cast<void>(deliver(record->path[index], notice));
    }

    if (record->depth > 0 && record->depth == shared && depth > shared) {
        setHoveredPart(record->path[0], 0);
    }

    notice.kind = PointerEvent::Kind::Enter;
    for (std::size_t index = depth - shared; index > 0; --index) {
        static_cast<void>(deliver(path[index - 1], notice));
    }

    if (depth > 0) {
        setHoveredPart(path[0], path[0].part);
    }

    std::copy_n(path.begin(), depth, record->path.begin());
    record->depth = depth;
}

void GuiLayer::leaveHover(Hover& record, const PointerEvent& event) {
    PointerEvent notice = event;
    notice.kind = PointerEvent::Kind::Leave;
    for (std::size_t index = 0; index < record.depth; ++index) {
        static_cast<void>(deliver(record.path[index], notice));
    }

    record = Hover{};
}

// The press of a pointer belongs to its target while the arena may still give the pointer away. A member that wins the pointer later, such as an outer row that wins a long press or an area that scrolls once the finger travels past the slop, takes the press over from where the pointer is, and an arena that ends without a winner, such as when a second finger shares the screen, cancels it.
void GuiLayer::follow(Press& record, const GestureArena::Decision& made) {
    const Target* winner = made.winner && *made.winner < record.memberCount ? &record.members[*made.winner] : nullptr;
    if (winner != nullptr && !record.pressed.isEmpty() && winner->isSame(record.pressed)) {
        win(record.pressed, made.gesture, findDragOrigin(record));
        record.swiping = made.gesture == GestureArena::Gesture::Swipe;
        if (made.reason == GestureArena::Reason::LongPress) {
            rest(record.pressed);
        }

        return;
    }

    if (made.gesture == GestureArena::Gesture::Claim || !record.holder.isEmpty()) {
        return;
    }

    if (!record.pressed.isEmpty()) {
        const PointerEvent cancel{.id = record.id, .kind = PointerEvent::Kind::Cancel, .device = record.device, .position = record.position, .time = record.time};
        static_cast<void>(deliver(record.pressed, cancel));
        record.pressed = {};
    }

    if (winner == nullptr) {
        return;
    }

    // A swipe counts from where the pointer went down and a drag from the end of the slop, while every other gesture takes the press over from where the pointer is.
    record.pressed = *winner;
    record.swiping = made.gesture == GestureArena::Gesture::Swipe;
    const bool drags = made.reason == GestureArena::Reason::Slop && takesPress(made.gesture);
    const math::Vec2 from = record.swiping ? record.start : (drags ? findDragOrigin(record) : record.position);
    const PointerEvent down{.id = record.id, .kind = PointerEvent::Kind::Down, .device = record.device, .position = from, .clicks = record.clicks, .time = record.time, .precise = record.precise};
    if (!deliver(record.pressed, down, findPart(record.pressed, record.position, down.isFingerLike()))) {
        record.pressed = {};
        return;
    }

    win(record.pressed, made.gesture, from);
    if (made.reason == GestureArena::Reason::LongPress) {
        rest(record.pressed);
    }
}

// Only the presses on a GUI or a region are kept, so the presses that the game takes never fill the decisions.
void GuiLayer::collectDecisions(double time) {
    for (const GestureArena::Decision& made : arena.getDecisions()) {
        Press* record = findPress(made.device, made.pointer);
        if (record == nullptr || record->memberCount == 0) {
            continue;
        }

        follow(*record, made);
        if (made.winner && takesPress(made.gesture) && !record->native) {
            backend.takePress(record->device, record->id);
        }

        const Target* winner = made.winner && *made.winner < record->memberCount ? &record->members[*made.winner] : nullptr;
        const bool scrolls = made.gesture == GestureArena::Gesture::ScrollHorizontal || made.gesture == GestureArena::Gesture::ScrollVertical;
        record->scrolled = winner != nullptr && scrolls ? made.winner : std::nullopt;
        if (record->scrolled) {
            backend.getScrollArbiter().setScrollWon(true);
        }

        if (decisions.size() == kKeptDecisions) {
            decisions.erase(decisions.begin());
        }

        decisions.push_back({.arena = made, .gui = winner != nullptr ? winner->gui : record->gui, .node = winner != nullptr ? winner->node : NodeHandle{}, .time = time});
    }

    arena.clearDecisions();
}

} // namespace haylen::ui
