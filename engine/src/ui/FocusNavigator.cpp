#include "haylen/ui/FocusNavigator.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <span>
#include <utility>

#include "haylen/ui/Component.hpp"
#include "haylen/ui/DragSession.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/NavigationInput.hpp"
#include "haylen/ui/input/KeyState.hpp"
#include "haylen/ui/input/PointerFrame.hpp"
#include "ui/FocusSearch.hpp"
#include "ui/Scroller.hpp"

namespace haylen::ui {

std::uint8_t FocusNavigator::toBit(FocusDirection direction) noexcept {
    return static_cast<std::uint8_t>(1U << static_cast<unsigned>(direction));
}

bool FocusNavigator::wrapsAlong(FocusWrap wrap, FocusDirection direction) noexcept {
    const bool horizontal = direction == FocusDirection::Left || direction == FocusDirection::Right;
    return wrap == FocusWrap::Both || wrap == (horizontal ? FocusWrap::Horizontal : FocusWrap::Vertical);
}

void FocusNavigator::update(const NavigationInput& navigation, const KeyState& keys, const std::bitset<NavigationInput::kActionCount>& withheld, input::InputDevice lastDevice, bool hasPointerDevice, const PointerFrame& pointer) {
    lastInput = lastDevice;
    pointerAvailable = hasPointerDevice;
    pointerDown = pointer.isAnyDown();
    pendingDirection.reset();
    pendingPaging.reset();
    pendingStep.reset();
    reveal = std::exchange(revealNext, 0);
    revealMoved = {};
    activatedId = 0;
    longPress.reset();

    // A player without a pointer only navigates, so the ring always shows, and a pointer press hides it until the player navigates again.
    if (!hasPointerDevice) {
        ringVisible = true;
    } else if (pointer.hasAnyBegun()) {
        ringVisible = false;
    }

    // An item that accept pressed stays held until accept goes up or presses again, and nothing else moves meanwhile, as while a control edits. An item that no longer draws, such as one of a scene that its press covered, holds nothing.
    const bool released = !keys.isDown(NavigationInput::Action::Accept) || keys.isPressed(NavigationInput::Action::Accept);
    if (heldId != 0 && (released || find(drawn, heldId) == nullptr)) {
        heldId = 0;
    }

    followHold(keys);
    const TargetId active = items.getActive() != 0 ? items.getActive() : heldId;
    const Target* current = find(drawn, focusId);
    cancelPressed = false;
    menuPressed = false;

    // The keys hold accept, cancel and the directions up while a node or a layer above took them, while the other actions come from the navigation.
    const auto pressed = [&navigation, &withheld](NavigationInput::Action action) { return navigation.isPressed(action) && !withheld.test(static_cast<std::size_t>(action)); };
    menuPressed = activeAtEnd == 0 && active == 0 && pressed(NavigationInput::Action::Menu);

    // Cancel belongs to a control being edited when the frame starts with one, which already let go of it.
    cancelPressed = activeAtEnd == 0 && active == 0 && keys.isPressed(NavigationInput::Action::Cancel);
    const bool accept = keys.isPressed(NavigationInput::Action::Accept);

    // Cancel first puts back what the pointer drags, whatever else it would close.
    if (drag.isDragged() && keys.isPressed(NavigationInput::Action::Cancel)) {
        drag.putBack();
        cancelPressed = false;
    }

    // A tab that a native view hands back moves on from its node, or as the Tab key does when its node was no target.
    if (const std::optional<std::pair<TargetId, bool>> handed = std::exchange(pendingTab, std::nullopt)) {
        const Target* named = find(drawn, handed->first);
        const Target* source = named != nullptr ? named : current;
        if (source != nullptr) {
            tab(*source, handed->second);
        } else {
            enter(handed->second);
        }

        return;
    }

    // A field that a direction left moves the focus on, unless the focus went elsewhere meanwhile.
    if (const std::optional<std::pair<TargetId, FocusDirection>> left = std::exchange(pendingLeave, std::nullopt)) {
        if (current != nullptr && current->id == left->first) {
            ringVisible = true;
            move(*current, left->second);
        }

        return;
    }

    // Tab walks the controls and the play areas in the order they draw, also out of a text field being edited.
    const input::KeyModifiers& modifiers = keys.getModifiers();
    const bool tabbing = !modifiers.control && !modifiers.alt && keys.isPressed(input::Key::Tab, true);
    if (tabbing && current != nullptr && (active == 0 || active == current->id)) {
        tab(*current, modifiers.shift);
        return;
    }

    if (tabbing && current == nullptr && active == 0) {
        enter(modifiers.shift);
        return;
    }

    if (active != 0) {
        return;
    }

    if (pressed(NavigationInput::Action::Focus)) {
        switchFocus(current);
        return;
    }

    if (cancelPressed && drag.isCarried()) {
        drag.cancel();
        cancelPressed = false;
    }

    // Cancel closes the overlay on top, and dialogs and windows take it themselves, so GUIs only hear it while no overlay is open.
    if (cancelPressed && overlays.closeTop()) {
        return;
    }

    if (cancelPressed) {
        cancel(current);
    }

    if (current == nullptr && (resumeFocus(keys) || returnFocus(keys, accept))) {
        return;
    }

    // The directions, accept and menu of a play area belong to the game, which reads them from the action map.
    if (current == nullptr || current->play || takeRevealing(*current, keys, accept)) {
        return;
    }

    if (accept) {
        ringVisible = true;
        pressByAccept(*current);
        return;
    }

    // The menu key is the long press of a control that no context menu lies around, as it is on the desktops.
    if (menuPressed && !drawn.nodes[current->node].longPresses.menu) {
        longPressTarget(current->id);
        return;
    }

    if (takePageAction(navigation, withheld, *current)) {
        return;
    }

    for (const auto& [action, direction] : kDirectionActions) {
        if (keys.isPressed(action, true)) {
            move(*current, direction, !keys.isPressed(action));
            return;
        }
    }
}

// The first direction after the focus left with its GUI, such as a panel that the player closed, brings it to the control nearest to where it was among the GUIs that share the focus.
bool FocusNavigator::resumeFocus(const KeyState& keys) {
    const bool directed = std::ranges::any_of(kDirectionActions, [&keys](const auto& entry) { return keys.isPressed(entry.first); });
    if (!lostPlace || !directed) {
        return false;
    }

    const math::Rect2D from = *std::exchange(lostPlace, std::nullopt);
    ringVisible = true;
    focusNearest(nullptr, from);
    return true;
}

// A direction or accept that starts from nothing goes back to the GUI that had the focus last and still shows, at the control that had it or at the one nearest to where it was, so a focus that got lost never leaves a player who navigates without a way on. A GUI that never had it, such as the HUD of a game that reads the directions itself, and the keys of a player with a pointer stay out of it.
bool FocusNavigator::returnFocus(const KeyState& keys, bool accept) {
    const Holder* holder = findReturn();
    const bool directed = accept || std::ranges::any_of(kDirectionActions, [&keys](const auto& entry) { return keys.isPressed(entry.first); });
    if (holder == nullptr || !directed) {
        return false;
    }

    ringVisible = true;
    navigated = true;
    if (const Target* last = find(drawn, holder->item)) {
        apply(*last);
    } else {
        focusNearest(holder->gui, holder->bounds);
    }

    return true;
}

const FocusNavigator::Holder* FocusNavigator::findReturn() const noexcept {
    if (keptByApp || !ringVisible || focusedItem != 0 || std::ranges::any_of(drawn.targets, &Target::play)) {
        return nullptr;
    }

    const auto shows = [this](const Holder& holder) { return std::ranges::any_of(drawn.targets, [this, &holder](const Target& target) { return target.navigable && drawn.nodes[target.node].gui == holder.gui; }); };
    const auto last = std::ranges::find_if(holders.rbegin(), holders.rend(), shows);
    return last != holders.rend() ? &*last : nullptr;
}

// Keeps the control that holds the focus as the last one of its GUI, with the GUI that held the focus last at the end.
void FocusNavigator::keepHolder() {
    keptByApp = false;
    if (focusedGui == nullptr || focusedPlay || !ringVisible) {
        return;
    }

    const auto known = std::ranges::find(holders, focusedGui, &Holder::gui);
    if (known != holders.end()) {
        std::rotate(known, known + 1, holders.end());
        holders.pop_back();
    }

    holders.push_back({.gui = focusedGui, .item = focusedItem, .bounds = focusedBounds});
}

// A direction or accept while the focused control lies outside the clip of its pane, such as an item that the wheel scrolled away, brings it back into view instead of moving or pressing.
bool FocusNavigator::takeRevealing(const Target& current, const KeyState& keys, bool accept) {
    if (current.shown) {
        return false;
    }

    const auto pressed = std::ranges::find_if(kDirectionActions, [&keys](const auto& entry) { return keys.isPressed(entry.first, true); });
    if (!accept && pressed == kDirectionActions.end()) {
        return false;
    }

    // The directions that scrolled the control away read on, while accept and a direction across the area still bring it back.
    const auto index = static_cast<std::size_t>(&current - drawn.targets.data());
    const auto reads = [this, &current, index, pressed](const Area& area) { return area.holds(index) && isAreaAlong(current, area, pressed->second); };
    if (!accept && readingFrom == current.id && std::ranges::any_of(drawn.areas, reads)) {
        return false;
    }

    readingFrom = 0;
    ringVisible = true;
    reveal = current.id;
    revealMoved = {};
    focusId = current.id;
    return true;
}

// The page actions go to the innermost collection around the focus, which scrolls and moves the focus itself while it draws.
bool FocusNavigator::takePageAction(const NavigationInput& navigation, const std::bitset<NavigationInput::kActionCount>& withheld, const Target& current) {
    constexpr std::array<std::pair<NavigationInput::Action, Paging::Kind>, 4> kPages{{
        {NavigationInput::Action::PagePrevious, Paging::Kind::Previous},
        {NavigationInput::Action::PageNext, Paging::Kind::Next},
        {NavigationInput::Action::First, Paging::Kind::First},
        {NavigationInput::Action::Last, Paging::Kind::Last},
    }};

    for (const auto& [action, kind] : kPages) {
        if (!navigation.isPressed(action) || withheld.test(static_cast<std::size_t>(action))) {
            continue;
        }

        if (const std::optional<std::size_t> scope = findCollection(drawn.nodes[current.node].scope)) {
            ringVisible = true;
            navigated = true;
            pendingPaging = {drawn.scopes[*scope].id, Paging{.kind = kind}};
        }

        return true;
    }

    return false;
}

void FocusNavigator::beginDraw() {
    building.nodeCount = 0;
    building.scopes.clear();
    building.targets.clear();
    building.guis.clear();
    building.areas.clear();
    levels.clear();
    cancelPanes.clear();
    awaited = false;
    drawingOverlays.clear();
    currentGui = nullptr;
    cellOwner = nullptr;
}

void FocusNavigator::beginOverlay(TargetId key) {
    drawingOverlays.push_back(key);
}

void FocusNavigator::endOverlay() {
    drawingOverlays.pop_back();
}

void FocusNavigator::beginGui(const Gui& gui) {
    currentGui = &gui;
    building.guis.push_back({.gui = &gui, .pane = panes.getCurrent(), .root = 0});
}

void FocusNavigator::enter(const Component& component, TargetId node, const math::Rect2D& bounds) {
    const Component::CommonProperties& common = component.getCommon();
    Level level{.component = &component, .id = node};
    if (!levels.empty()) {
        level.focusable = levels.back().focusable;
        level.navigable = levels.back().navigable;
        level.ring = levels.back().ring;
        level.scope = levels.back().scope;
    }

    level.focusable = level.focusable && common.focusable;
    level.navigable = level.navigable && common.focusMode == FocusMode::Navigation;
    level.ring = level.ring && common.focusRing;
    if (common.focusScope || common.focusWrap != FocusWrap::None) {
        building.scopes.push_back({.id = node, .bounds = bounds, .trap = common.focusScope, .wrap = common.focusWrap, .parent = level.scope});
        level.scope = building.scopes.size() - 1;
    }

    // The innermost of the context menus and the nodes that listen takes a long press, and a context menu that listens takes it for both.
    if (!levels.empty()) {
        level.longPresses = levels.back().longPresses;
    }

    if (component.opensMenu()) {
        level.longPresses = {.menu = true};
    }

    if (component.isListening(Component::Notice::LongPress)) {
        level.longPresses.listener = node;
        level.longPresses.overlay = drawingOverlays.empty() ? 0 : drawingOverlays.back();
    }

    if (!building.guis.empty() && building.guis.back().root == 0) {
        building.guis.back().root = node;
    }

    levels.push_back(level);
}

void FocusNavigator::leave() {
    levels.pop_back();
}

void FocusNavigator::addTarget(TargetId item, const math::Rect2D& bounds) {
    addItem(item, bounds, false, isInClip(bounds), false);
}

void FocusNavigator::addTextTarget(TargetId item, const math::Rect2D& bounds) {
    addItem(item, bounds, false, isInClip(bounds), true);
}

bool FocusNavigator::isInClip(const math::Rect2D& bounds) const {
    const math::Rect2D clip = panes.getClip();
    return bounds.x < clip.getRight() && bounds.getRight() > clip.x && bounds.y < clip.getBottom() && bounds.getBottom() > clip.y;
}

void FocusNavigator::addPlayArea(TargetId item, const math::Rect2D& bounds) {
    addItem(item, bounds, true, true, false);
}

void FocusNavigator::addProxyTarget(TargetId item, const math::Rect2D& bounds) {
    addItem(item, bounds, false, false, false);
}

void FocusNavigator::addItem(TargetId item, const math::Rect2D& bounds, bool play, bool shown, bool inputable) {
    if (suspended || levels.empty() || !levels.back().focusable || items.isDisabled()) {
        return;
    }

    // A component becomes a node the first time it registers a target in a frame, so components without targets cost nothing. The targets a collection registers for its cells each name their own item, so each one is a node.
    Level& level = levels.back();
    if (!level.node || (cellOwner != nullptr && level.component == cellOwner)) {
        level.node = addNode(level);
    }

    building.targets.push_back({.id = item, .pane = panes.getCurrent(), .bounds = bounds, .place = bounds, .node = *level.node, .inputable = inputable, .play = play, .shown = shown, .navigable = level.navigable, .overlay = drawingOverlays.empty() ? 0 : drawingOverlays.back()});
    if (item == focusId && requested && requested->item == item) {
        requested.reset();
    }

    if (item == focusId && departed != 0) {
        const TargetId from = std::exchange(departed, 0);
        remember(building, building.targets.back(), from);
        keepControl(building.targets.back(), from);
    }
}

// The nodes of a frame take the slots of the frame before the last one, so their names reuse the storage those names had.
std::size_t FocusNavigator::addNode(const Level& level) {
    if (building.nodeCount == building.nodes.size()) {
        building.nodes.emplace_back();
    }

    const bool inCell = cellOwner != nullptr;
    Node& node = building.nodes[building.nodeCount];
    node.id = level.id;
    node.gui = currentGui;
    node.handle = level.component->getHandle();
    node.name.assign(inCell ? cellOwner->getId() : level.component->getId());
    node.item.assign(inCell ? cellItem : std::string_view());
    node.part.assign(inCell && level.component != cellOwner ? std::string_view(level.component->getId()) : std::string_view());
    node.neighbors = level.component->getCommon().focusNeighbors;
    node.usedDirections = 0;
    node.scope = level.scope;
    node.longPresses = level.longPresses;
    node.holds = level.longPresses.listener != 0 && (level.longPresses.listener == level.id || !level.component->answersAccept());

    for (const FocusDirection direction : {FocusDirection::Left, FocusDirection::Right, FocusDirection::Up, FocusDirection::Down}) {
        if (level.component->usesFocusDirection(direction)) {
            node.usedDirections |= toBit(direction);
        }
    }

    return building.nodeCount++;
}

// The collection reuses the scope a focus wrap of its own opened, so its wraps along the axis reach it.
void FocusNavigator::beginCollection(const math::Rect2D& bounds, bool horizontal, TargetId preferred) {
    Level& level = levels.back();
    if (!level.scope || building.scopes[*level.scope].id != level.id) {
        building.scopes.push_back({.id = level.id, .bounds = bounds, .trap = false, .wrap = FocusWrap::None, .parent = level.scope});
        level.scope = building.scopes.size() - 1;
    }

    Scope& scope = building.scopes[*level.scope];
    scope.bounds = bounds;
    scope.collection = true;
    scope.horizontal = horizontal;
    scope.preferred = preferred;
}

std::optional<FocusNavigator::Paging> FocusNavigator::takePaging() {
    if (!pendingPaging || levels.empty() || !levels.back().scope || building.scopes[*levels.back().scope].id != pendingPaging->first) {
        return std::nullopt;
    }

    return std::exchange(pendingPaging, std::nullopt)->second;
}

void FocusNavigator::enterCell(const Component& collection, std::string_view item) {
    cellOwner = &collection;
    cellItem = item;
}

void FocusNavigator::leaveCell() noexcept {
    cellOwner = nullptr;
    cellItem = {};
}

std::optional<TargetId> FocusNavigator::findFocusedSince(std::size_t first) const {
    if (focusId == 0 || !hasTargetSince(first, focusId)) {
        return std::nullopt;
    }

    return focusId;
}

std::optional<double> FocusNavigator::revealIn(std::size_t first, const math::Rect2D& view, bool horizontal, double current, double maximum, double room) {
    if (reveal == 0) {
        return std::nullopt;
    }

    const auto begin = building.targets.begin() + static_cast<std::ptrdiff_t>(std::min(first, building.targets.size()));
    const auto found = std::find_if(begin, building.targets.end(), [this](const Target& target) { return target.id == reveal; });
    if (found == building.targets.end()) {
        return std::nullopt;
    }

    const math::Rect2D shown = found->bounds.translated(revealMoved);
    const double position = horizontal ? shown.x - view.x : shown.y - view.y;
    const double length = horizontal ? shown.width : shown.height;
    const double reach = horizontal ? view.width : view.height;
    const double kept = std::clamp((reach - length) * 0.5, 0.0, room);
    const double offset = std::clamp(current + Scroller::getNearestShift(position - kept, length + kept * 2.0, reach), 0.0, maximum);
    const auto moved = static_cast<float>(offset - current);
    revealMoved -= horizontal ? math::Vec2{moved, 0.0F} : math::Vec2{0.0F, moved};
    return offset;
}

void FocusNavigator::addScrollArea(const ScrollArea& area) {
    if (suspended || levels.empty()) {
        return;
    }

    building.areas.push_back({.place = area, .lastTarget = building.targets.size(), .gui = currentGui, .scope = levels.back().scope, .overlay = drawingOverlays.empty() ? 0 : drawingOverlays.back()});
}

void FocusNavigator::spanSince(std::size_t first, const math::Rect2D& bounds) noexcept {
    if (building.targets.size() == first + 1) {
        building.targets.back().place = bounds;
    }
}

std::optional<int> FocusNavigator::takeStep(TargetId area) noexcept {
    if (!pendingStep || pendingStep->first != area) {
        return std::nullopt;
    }

    return std::exchange(pendingStep, std::nullopt)->second;
}

bool FocusNavigator::hasNavigableSince(std::size_t first) const noexcept {
    const auto begin = building.targets.begin() + static_cast<std::ptrdiff_t>(std::min(first, building.targets.size()));
    return std::any_of(begin, building.targets.end(), [](const Target& target) { return target.navigable; });
}

bool FocusNavigator::hasTargetSince(std::size_t first, TargetId item) const {
    const auto begin = building.targets.begin() + static_cast<std::ptrdiff_t>(std::min(first, building.targets.size()));
    return item != 0 && std::any_of(begin, building.targets.end(), [item](const Target& target) { return target.id == item; });
}

void FocusNavigator::markShownSince(std::size_t first) noexcept {
    for (std::size_t index = first; index < building.targets.size(); ++index) {
        building.targets[index].shown = true;
    }
}

bool FocusNavigator::focusFirstSince(std::size_t first) {
    if (first >= building.targets.size()) {
        return false;
    }

    const Target target = building.targets[first];
    focus(target.id, target.bounds);
    return true;
}

void FocusNavigator::endDraw() {
    if (requested && requested->item == focusId) {
        returnFromRequest();
    }

    departed = 0;
    const TargetId active = items.getActive();
    const TargetId lost = hasLostView() ? focusId : 0;
    const math::Rect2D place = focusedBounds;
    const bool leaves = focusedShared && !cleared;
    const bool dropped = cleared;
    std::swap(drawn, building);
    levels.clear();
    notices.clear();
    arrival = 0;

    // An overlay that closed, or stopped drawing, hands the focus back to where it was before it opened.
    overlays.endFrame();
    if (const std::optional<TargetId> back = overlays.takeReturnFocus()) {
        const Target* returned = find(drawn, *back);
        const Target* focused = find(drawn, focusId);
        if (returned != nullptr || focused == nullptr) {
            focusId = returned != nullptr ? *back : 0;
        }
    }

    // A target that starts to edit takes the focus, such as a text field that a press or a script started to edit.
    if (active != 0 && active != editedAtEnd && find(drawn, active) != nullptr) {
        focusId = active;
        requested.reset();
    }

    editedAtEnd = active;
    activeAtEnd = active != 0 ? active : heldId;

    parkHistory();
    if (find(drawn, focusId) == nullptr && focusedItem != 0 && (focusId == focusedItem || focusId == 0)) {
        const bool draws = hasTargets(focusedGui);
        if (!draws && focusedGui != nullptr) {
            park(*focusedGui, focusedItem);
        }

        restore();
        if (!cleared && !awaited && draws && focusId == 0) {
            focusNearest(focusedGui, focusedBounds);
        }
    }

    cleared = false;
    focusOverlay();
    unpark();
    enterSought();
    answerRequest();

    if (dropped || find(drawn, focusId) != nullptr) {
        lostPlace.reset();
    } else if (leaves) {
        lostPlace = place;
    }

    // A control that its area showed stays in view once the area gets smaller, such as when a bar comes, while one that the player scrolled away stays there.
    if (lost != 0 && lost == focusId) {
        revealNext = lost;
    }

    revealedLast = reveal;
    const Target* focused = find(drawn, focusId);
    const Node* node = focused != nullptr ? &drawn.nodes[focused->node] : nullptr;
    const TargetId owner = node != nullptr ? node->id : 0;
    if (owner != focusedNode) {
        if (focusedNode != 0) {
            notify(focusedNode, Notice::Blur);
        }

        if (owner != 0) {
            notify(owner, Notice::Focus);
        }

        arrival = navigated ? owner : 0;
        focusedNode = owner;
    }

    navigated = false;
    editing = heldId != 0 || active != 0;
    hold(focused);
}

void FocusNavigator::hold(const Target* focused) {
    const Node* node = focused != nullptr ? &drawn.nodes[focused->node] : nullptr;
    focusedItem = focused != nullptr ? focused->id : 0;
    focusedPlay = focused != nullptr && focused->play;
    focusedShared = node != nullptr && node->gui != nullptr && node->gui->hasSharedFocus();
    focusedGui = node != nullptr ? node->gui : nullptr;
    focusedHandle = node != nullptr ? node->handle : NodeHandle();
    focusedName.assign(node != nullptr ? std::string_view(node->name) : std::string_view());
    focusedCellItem.assign(node != nullptr ? std::string_view(node->item) : std::string_view());
    focusedPart.assign(node != nullptr ? std::string_view(node->part) : std::string_view());
    focusedPane = focused != nullptr ? focused->pane : std::nullopt;
    focusedBounds = focused != nullptr ? focused->bounds : math::Rect2D{};
    if (focused != nullptr) {
        keepHolder();
    }

    returnAnswered = findReturn() != nullptr;
    cancelAnswered = editing || focusedItem != 0 || !overlays.isEmpty() || drag.isActive() || std::ranges::find(cancelPanes, focusedPane) != cancelPanes.end();
    acceptAnswered = editing || returnAnswered || (focusedItem != 0 && !focusedPlay);
    focusAnswered = focusedItem != 0 || std::ranges::any_of(drawn.targets, &Target::play);
}

FocusNavigator::Owner FocusNavigator::getOwner() const noexcept {
    if (focusedItem == 0) {
        return Owner::None;
    }

    return focusedPlay ? Owner::PlayArea : Owner::Control;
}

// A component may take the focus before it registers its target in the frame, such as a text field that starts to edit, so the target then finds out as it registers where the focus came from.
void FocusNavigator::arriveAt(TargetId item, const math::Rect2D& bounds) {
    requested.reset();
    if (const Target* target = find(building, item)) {
        remember(building, *target, focusId);
        keepControl(*target, focusId);
        return;
    }

    requested = Request{.gui = currentGui, .item = item, .bounds = bounds};
    if (departed == 0) {
        departed = focusId;
    }
}

// A control that the app asked to focus while it takes no focus, such as a button that waits disabled for its data, leaves the focus where it was, so the GUI that had it still keeps its control for the way back.
void FocusNavigator::returnFromRequest() {
    focusId = departed;
    const Frame& frame = find(building, departed) != nullptr ? building : drawn;
    const Target* const before = find(frame, departed);
    focusedGui = before != nullptr ? frame.nodes[before->node].gui : nullptr;
    focusedPane = before != nullptr ? before->pane : std::nullopt;
    focusedBounds = before != nullptr ? before->bounds : math::Rect2D{};
}

// The control that waits takes the focus once it can, unless the focus went elsewhere meanwhile. Until then a player who navigates has the control nearest to it, since no direction starts from nothing.
void FocusNavigator::answerRequest() {
    if (!requested) {
        return;
    }

    const Target* const focused = find(drawn, focusId);
    const Target* const target = find(drawn, requested->item);
    if (target == nullptr) {
        if (focused == nullptr) {
            const Request waiting = *requested;
            focusNearest(waiting.gui, waiting.bounds);
            requested = waiting;
        }

        return;
    }

    if (focused == nullptr || (drawn.nodes[focused->node].gui == requested->gui && focused->overlay == target->overlay)) {
        focusId = target->id;
        revealNext = target->id;
    }

    requested.reset();
}

void FocusNavigator::focus(TargetId item, const math::Rect2D& bounds) {
    reveal = item;
    revealMoved = {};
    ringVisible = ringVisible || lastInput == input::InputDevice::Gamepad || !pointerAvailable;

    arriveAt(item, bounds);
    focusId = item;
    given = 0;
    tabbedBackward = 0;
    focusedGui = currentGui;
    focusedPane = panes.getCurrent();
    focusedBounds = bounds;
}

void FocusNavigator::focusPressed(TargetId item, const math::Rect2D& bounds) {
    arriveAt(item, bounds);
    focusId = item;
    given = 0;
    tabbedBackward = 0;
    focusedGui = currentGui;
    focusedPane = panes.getCurrent();
    focusedBounds = bounds;
}

void FocusNavigator::forget(const Gui& gui) {
    std::erase_if(parked, [&gui](const auto& entry) { return entry.first == &gui; });
    std::erase_if(holders, [&gui](const Holder& holder) { return holder.gui == &gui; });
    if (sought == &gui) {
        sought = nullptr;
    }

    if (requested && requested->gui == &gui) {
        requested.reset();
    }

    if (focusedGui == &gui) {
        focusedGui = nullptr;
    }

    for (Frame* frame : {&drawn, &building}) {
        for (Node& node : frame->nodes) {
            if (node.gui == &gui) {
                node.gui = nullptr;
            }
        }

        for (GuiEntry& entry : frame->guis) {
            if (entry.gui == &gui) {
                entry.gui = nullptr;
            }
        }
    }
}

void FocusNavigator::parkFocus() {
    if (focusedGui == nullptr || focusedItem == 0) {
        return;
    }

    park(*focusedGui, focusedItem);
}

void FocusNavigator::park(const Gui& gui, TargetId item) {
    std::erase_if(parked, [&gui](const auto& entry) { return entry.first == &gui; });
    parked.emplace_back(&gui, item);
}

// A GUI that stops drawing after the focus left it for another GUI, such as the list under a scene that opened over it, keeps the control that the focus left there, whatever the GUIs above it do until it draws again.
void FocusNavigator::parkHistory() {
    for (auto item = history.begin(); item != history.end();) {
        const Target* last = find(building, *item);
        const Gui* gui = last != nullptr ? building.nodes[last->node].gui : nullptr;
        if (gui == nullptr || hasTargets(gui)) {
            ++item;
            continue;
        }

        park(*gui, *item);
        item = history.erase(item);
    }
}

void FocusNavigator::seekFocus(const Gui& gui) noexcept {
    sought = &gui;
}

void FocusNavigator::clear() {
    focusId = 0;
    cleared = true;
    keptByApp = true;
    sought = nullptr;
    requested.reset();
    history.clear();
}

bool FocusNavigator::isFocusable() const noexcept {
    return levels.empty() || levels.back().focusable;
}

bool FocusNavigator::hasFocusHere() const {
    return focusId != 0 && focusId != given && focusedGui == currentGui && focusedPane == panes.getCurrent();
}

bool FocusNavigator::answerCancel(std::optional<Panes::Id> pane) {
    if (!pane) {
        return false;
    }

    cancelPanes.push_back(pane);

    return cancelPressed && overlays.isEmpty() && focusedPane == pane;
}

std::optional<math::Rect2D> FocusNavigator::findFocusIn(const math::Rect2D& area) const {
    if (focusedItem == 0 || focusedPane != panes.getCurrent() || !area.contains(focusedBounds.getCenter())) {
        return std::nullopt;
    }

    return focusedBounds;
}

bool FocusNavigator::isRingShown(TargetId item) const {
    return ringVisible && item == focusId && (levels.empty() || levels.back().ring);
}

std::optional<FocusDirection> FocusNavigator::takeDirection(TargetId node) {
    if (!pendingDirection || pendingDirection->first != node) {
        return std::nullopt;
    }

    return std::exchange(pendingDirection, std::nullopt)->second;
}

bool FocusNavigator::takeArrival(TargetId node) noexcept {
    if (node != arrival) {
        return false;
    }

    arrival = 0;
    return true;
}

std::optional<FocusNavigator::Notice> FocusNavigator::takeNotice(TargetId node) noexcept {
    const auto found = std::ranges::find(notices, node, &std::pair<TargetId, Notice>::first);
    if (found == notices.end()) {
        return std::nullopt;
    }

    const Notice notice = found->second;
    notices.erase(found);
    return notice;
}

const Gui* FocusNavigator::getFocusedGui() const noexcept {
    return focusedItem != 0 ? focusedGui : nullptr;
}

NodeHandle FocusNavigator::getFocusedNode() const noexcept {
    return focusedItem != 0 && focusedGui != nullptr ? focusedHandle : NodeHandle();
}

std::string_view FocusNavigator::getFocusedName() const noexcept {
    return focusedName;
}

std::string_view FocusNavigator::getFocusedItem() const noexcept {
    return focusedCellItem;
}

std::string_view FocusNavigator::getFocusedPart() const noexcept {
    return focusedPart;
}

void FocusNavigator::collectTargets(std::vector<DrawnTarget>& out) const {
    for (const Target& target : drawn.targets) {
        const Node& node = drawn.nodes[target.node];
        out.push_back({.node = node.name, .item = node.item, .part = node.part, .gui = node.gui, .bounds = target.bounds, .focused = focusedItem != 0 && target.id == focusedItem, .play = target.play, .shown = target.shown, .inputable = target.inputable});
    }
}

const FocusNavigator::Target* FocusNavigator::find(const Frame& frame, TargetId item) const noexcept {
    if (item == 0) {
        return nullptr;
    }

    const auto found = std::ranges::find(frame.targets, item, &Target::id);
    return found != frame.targets.end() ? &*found : nullptr;
}

const FocusNavigator::Target* FocusNavigator::findNamed(const Gui* gui, std::string_view name) const noexcept {
    // clang-format off
    const auto found = std::ranges::find_if(drawn.targets, [&](const Target& target) {
        const Node& node = drawn.nodes[target.node];
        return node.gui == gui && node.name == name;
    });
    // clang-format on

    return found != drawn.targets.end() ? &*found : nullptr;
}

std::optional<std::size_t> FocusNavigator::findTrap(std::optional<std::size_t> scope) const noexcept {
    while (scope && !drawn.scopes[*scope].trap) {
        scope = drawn.scopes[*scope].parent;
    }

    return scope;
}

std::optional<std::size_t> FocusNavigator::findWrap(std::optional<std::size_t> scope, std::optional<std::size_t> trap, FocusDirection direction) const noexcept {
    for (; scope; scope = drawn.scopes[*scope].parent) {
        if (wrapsAlong(drawn.scopes[*scope].wrap, direction)) {
            return scope;
        }

        if (scope == trap) {
            break;
        }
    }

    return std::nullopt;
}

bool FocusNavigator::isInside(const Target& target, std::optional<std::size_t> scope) const noexcept {
    if (!scope) {
        return true;
    }

    for (std::optional<std::size_t> current = drawn.nodes[target.node].scope; current; current = drawn.scopes[*current].parent) {
        if (current == scope) {
            return true;
        }
    }

    return false;
}

// A GUI is a navigation space of its own, and GUIs that share the focus form one together, while the nodes of an unmounted GUI belong to no space.
bool FocusNavigator::isSameSpace(const Gui* first, const Gui* second) noexcept {
    if (first == nullptr || second == nullptr) {
        return false;
    }

    return first == second || (first->hasSharedFocus() && second->hasSharedFocus());
}

// Peers share the navigation space, the innermost focus scope and the overlay they lie in, so the focus never enters a scope it is not in, and an overlay keeps the focus inside it.
bool FocusNavigator::isPeer(const Target& source, const Target& target) const noexcept {
    const Node& origin = drawn.nodes[source.node];
    const Node& node = drawn.nodes[target.node];
    return isSameSpace(node.gui, origin.gui) && source.overlay == target.overlay && findTrap(node.scope) == findTrap(origin.scope);
}

// A control that an area scrolled away lies nowhere on the screen, so while an area shows none of its controls, the search finds the area where it shows and moves toward the control nearest to its view.
std::optional<FocusNavigator::Found> FocusNavigator::search(const Target& source, const math::Rect2D& from, std::optional<std::size_t> scope, FocusDirection direction, const Area* area) const {
    const std::size_t first = area != nullptr ? area->place.firstTarget : 0;
    const std::size_t last = area != nullptr ? area->lastTarget : drawn.targets.size();
    std::vector<const Area*> hiding;
    std::vector<Found> candidates;
    for (const Area& inner : drawn.areas) {
        const bool within = inner.place.firstTarget >= first && inner.lastTarget <= last;
        const Target* hidden = within ? findHidden(source, inner, direction) : nullptr;
        if (hidden != nullptr && isInside(*hidden, scope)) {
            hiding.push_back(&inner);
            candidates.push_back({.target = hidden, .bounds = inner.place.view, .hidden = true});
        }
    }

    for (std::size_t index = first; index < last; ++index) {
        const Target& target = drawn.targets[index];
        const bool reached = target.id != source.id && target.navigable && isPeer(source, target) && isInside(target, scope);
        if (reached && std::ranges::none_of(hiding, [index](const Area* inner) { return inner->holds(index); })) {
            candidates.push_back({.target = &target, .bounds = target.place});
        }
    }

    std::vector<math::Rect2D> bounds;
    std::ranges::transform(candidates, std::back_inserter(bounds), &Found::bounds);
    const std::optional<std::size_t> found = FocusSearch::find(from, bounds, direction);
    return found ? std::optional(candidates[*found]) : std::nullopt;
}

// A control that the areas around it scrolled away leaves from the edge of their view that lies nearest to it, since the place where it would stand past the view can lie beyond the controls around the area.
math::Rect2D FocusNavigator::getDeparture(const Target& source, const Area* within) const noexcept {
    const auto index = static_cast<std::size_t>(&source - drawn.targets.data());
    math::Rect2D place = source.place;
    for (const Area& area : drawn.areas) {
        if (&area == within) {
            break;
        }

        const math::Rect2D& view = area.place.view;
        if (!area.holds(index) || place.intersects(view)) {
            continue;
        }

        const double across = Scroller::getNearestShift(place.x - view.x, place.width, view.width);
        const double down = Scroller::getNearestShift(place.y - view.y, place.height, view.height);
        place = place.translated({static_cast<float>(-across), static_cast<float>(-down)});
    }

    return place;
}

// A node that wraps along the direction keeps the move inside it and starts again from its other side when nothing lies ahead. A collection does not draw every item, so it answers a wrap along its axis itself.
std::optional<FocusNavigator::Found> FocusNavigator::searchAround(const Target& source, FocusDirection direction) {
    const Node& node = drawn.nodes[source.node];
    const std::optional<std::size_t> trap = findTrap(node.scope);
    const std::optional<std::size_t> wrap = findWrap(node.scope, trap, direction);
    const math::Rect2D place = getDeparture(source);
    if (!wrap) {
        return search(source, place, trap, direction);
    }

    if (const std::optional<Found> ahead = search(source, place, wrap, direction)) {
        return ahead;
    }

    const Scope& scope = drawn.scopes[*wrap];
    const bool horizontal = direction == FocusDirection::Left || direction == FocusDirection::Right;
    if (scope.collection && horizontal == scope.horizontal) {
        pendingPaging = {scope.id, Paging{.kind = Paging::Kind::Wrap, .direction = direction}};
        return std::nullopt;
    }

    return search(source, FocusSearch::wrap(place, scope.bounds, direction), wrap, direction);
}

std::optional<std::size_t> FocusNavigator::findCollection(std::optional<std::size_t> scope) const noexcept {
    while (scope && !drawn.scopes[*scope].collection) {
        scope = drawn.scopes[*scope].parent;
    }

    return scope;
}

// A move that enters a collection from outside lands on the item that had the focus there last, when the collection remembers it and draws it.
const FocusNavigator::Target& FocusNavigator::prefer(const Target& source, const Target& target) const noexcept {
    const std::optional<std::size_t> scope = findCollection(drawn.nodes[target.node].scope);
    if (!scope || drawn.scopes[*scope].preferred == 0 || isInside(source, scope)) {
        return target;
    }

    const Target* preferred = find(drawn, drawn.scopes[*scope].preferred);
    return preferred != nullptr ? *preferred : target;
}

// The play area of the GUI that holds the focus, or of the topmost GUI that draws one while nothing has the focus.
const FocusNavigator::Target* FocusNavigator::findPlayArea(const Target* source) const noexcept {
    const Gui* gui = source != nullptr ? drawn.nodes[source->node].gui : nullptr;
    const Target* found = nullptr;
    for (const Target& target : drawn.targets) {
        if (target.play && (gui == nullptr || drawn.nodes[target.node].gui == gui)) {
            found = &target;

            if (gui != nullptr) {
                break;
            }
        }
    }

    return found;
}

// The control that had the focus before the play area took it, or else the first control of the GUI of the play area.
const FocusNavigator::Target* FocusNavigator::findControl(const Target& playArea) const noexcept {
    const Gui* gui = drawn.nodes[playArea.node].gui;
    if (const Target* remembered = find(drawn, returnControl); remembered != nullptr && drawn.nodes[remembered->node].gui == gui) {
        return remembered;
    }

    const auto first = std::ranges::find_if(drawn.targets, [&](const Target& target) { return !target.play && target.navigable && drawn.nodes[target.node].gui == gui; });
    return first != drawn.targets.end() ? &*first : nullptr;
}

TargetId FocusNavigator::getTrapId(const Frame& frame, const Target& target) const noexcept {
    for (std::optional<std::size_t> scope = frame.nodes[target.node].scope; scope; scope = frame.scopes[*scope].parent) {
        if (frame.scopes[*scope].trap) {
            return frame.scopes[*scope].id;
        }
    }

    return 0;
}

// The action `uiFocus` moves the focus from a play area to the controls of its GUI and back, showing the ring where it lands.
void FocusNavigator::switchFocus(const Target* source) {
    const Target* target = source != nullptr && source->play ? findControl(*source) : findPlayArea(source);
    if (target == nullptr) {
        return;
    }

    ringVisible = true;
    navigated = true;
    apply(*target);
}

// A control that used the first press of a direction keeps the focus while the press is held, such as a table that scrolls to its end, and the next press moves on.
void FocusNavigator::move(const Target& source, FocusDirection direction, bool repeated) {
    if (!repeated) {
        usedDirection.reset();
    }

    // The first move of a player who could not see the ring only shows where the focus is.
    if (!ringVisible) {
        ringVisible = true;
        return;
    }

    const Node& node = drawn.nodes[source.node];
    if ((node.usedDirections & toBit(direction)) != 0) {
        pendingDirection = {node.id, direction};
        usedDirection = pendingDirection;
        return;
    }

    if (usedDirection == std::pair(node.id, direction)) {
        return;
    }

    navigated = true;

    // A neighbor named explicitly wins over the search, and a node that names itself keeps the focus.
    const std::string& neighbor = node.neighbors[static_cast<std::size_t>(direction)];
    if (!neighbor.empty() && neighbor == node.name) {
        return;
    }

    if (!neighbor.empty()) {
        if (const Target* target = findNamed(node.gui, neighbor)) {
            apply(*target);
            return;
        }
    }

    if (moveInAreas(source, direction)) {
        return;
    }

    const std::optional<Found> found = searchAround(source, direction);
    if (found && !scrollToward(source, *found->target, direction)) {
        apply(prefer(source, *found->target));
    }
}

bool FocusNavigator::isSideways(FocusDirection direction) noexcept {
    return direction == FocusDirection::Left || direction == FocusDirection::Right;
}

bool FocusNavigator::isForward(FocusDirection direction) noexcept {
    return direction == FocusDirection::Right || direction == FocusDirection::Down;
}

float FocusNavigator::getLength(const ScrollArea& area) noexcept {
    return area.horizontal ? area.view.width : area.view.height;
}

bool FocusNavigator::isInView(const Target& target, const ScrollArea& area) noexcept {
    const float position = area.horizontal ? target.bounds.x - area.view.x : target.bounds.y - area.view.y;
    const float length = area.horizontal ? target.bounds.width : target.bounds.height;
    return std::fabs(Scroller::getNearestShift(position, length, getLength(area))) <= kSettleDistance;
}

// An area whose content fit in the last frame was no area then, so its target only had to show. Nothing comes back while the pointer holds the screen or the content still moves, which leaves the scroll to the player.
bool FocusNavigator::hasLostView() const noexcept {
    const Target* now = find(building, focusId);
    const Target* before = find(drawn, focusId);
    if (pointerDown || now == nullptr || before == nullptr || now->play) {
        return false;
    }

    const auto index = static_cast<std::size_t>(now - building.targets.data());
    // clang-format off
    return std::ranges::any_of(building.areas, [this, now, before, index](const Area& area) {
        if (!area.holds(index) || !area.place.resting || isInView(*now, area.place)) {
            return false;
        }

        const bool revealed = revealedLast == focusId;
        const auto last = std::ranges::find_if(drawn.areas, [&area](const Area& entry) { return entry.place.id == area.place.id; });
        if (last == drawn.areas.end()) {
            return revealed || before->shown;
        }

        const bool resized = last->place.view.getSize() != area.place.view.getSize();
        return resized && (revealed || isInView(*before, last->place));
    });
    // clang-format on
}

float FocusNavigator::getGap(const math::Rect2D& bounds, const ScrollArea& area, FocusDirection direction) noexcept {
    const math::Rect2D place = bounds.translated(area.horizontal ? math::Vec2{-area.moving, 0.0F} : math::Vec2{0.0F, -area.moving});
    if (isForward(direction)) {
        return area.horizontal ? place.x - area.view.getRight() : place.y - area.view.getBottom();
    }

    return area.horizontal ? area.view.x - place.getRight() : area.view.y - place.getBottom();
}

bool FocusNavigator::isAreaAlong(const Target& source, const Area& area, FocusDirection direction) const noexcept {
    const Node& node = drawn.nodes[source.node];
    return area.place.horizontal == isSideways(direction) && isSameSpace(area.gui, node.gui) && area.overlay == source.overlay && findTrap(area.scope) == findTrap(node.scope);
}

// The innermost area whose content goes on answers. A control that the directions scrolled away takes the focus again once they come back to it. An area inside this one that hides its controls comes into view by half before it scrolls itself. A short rest without a control scrolls in while the focus leaves.
bool FocusNavigator::moveInAreas(const Target& source, FocusDirection direction) {
    const auto index = static_cast<std::size_t>(&source - drawn.targets.data());
    const std::optional<std::size_t> trap = findTrap(drawn.nodes[source.node].scope);
    for (const Area& area : drawn.areas) {
        const float rest = isForward(direction) ? area.place.after : area.place.before;
        if (!area.holds(index) || !isAreaAlong(source, area, direction) || rest <= kSettleDistance) {
            continue;
        }

        const float length = getLength(area.place);
        const bool returning = !source.shown && getGap(source.bounds, area.place, direction) >= 0.0F;
        const std::optional<Found> next = returning ? Found{.target = &source, .bounds = source.bounds} : search(source, getDeparture(source, &area), trap, direction, &area);
        if (next) {
            const float shownLength = std::min(isSideways(direction) ? next->bounds.width : next->bounds.height, length);
            const float reach = next->hidden ? -shownLength * kReachShare : length * kReachShare;
            if (getGap(next->bounds, area.place, direction) <= reach) {
                if (!scrollToward(source, *next->target, direction)) {
                    apply(prefer(source, *next->target));
                }

                return true;
            }
        }

        pendingStep = {area.place.id, isForward(direction) ? 1 : -1};
        if (next || rest > length * kRestShare) {
            readingFrom = source.id;
            return true;
        }
    }

    return false;
}

bool FocusNavigator::scrollToward(const Target& source, const Target& target, FocusDirection direction) {
    const auto from = static_cast<std::size_t>(&source - drawn.targets.data());
    const auto to = static_cast<std::size_t>(&target - drawn.targets.data());
    for (const Area& area : drawn.areas) {
        const bool enters = area.holds(to) && !area.holds(from) && isAreaAlong(source, area, direction);
        if (enters && getGap(target.bounds, area.place, direction) > getLength(area.place) * kReachShare) {
            pendingStep = {area.place.id, isForward(direction) ? 1 : -1};
            return true;
        }
    }

    return false;
}

const FocusNavigator::Target* FocusNavigator::findHidden(const Target& source, const Area& area, FocusDirection direction) const noexcept {
    const auto from = static_cast<std::size_t>(&source - drawn.targets.data());
    if (area.holds(from) || !isAreaAlong(source, area, direction)) {
        return nullptr;
    }

    const math::Vec2 middle = area.place.view.getCenter();
    const Target* nearest = nullptr;
    float closest = std::numeric_limits<float>::max();
    for (const Target& target : std::span(drawn.targets).subspan(area.place.firstTarget, area.lastTarget - area.place.firstTarget)) {
        if (!target.navigable || !isPeer(source, target)) {
            continue;
        }

        if (target.bounds.intersects(area.place.view)) {
            return nullptr;
        }

        const float distance = math::Vec2::distanceSquared(middle, target.bounds.getCenter());
        if (distance < closest) {
            closest = distance;
            nearest = &target;
        }
    }

    return nearest;
}

// A text field that tab reaches starts editing, so typing moves on from field to field, and a field that tab leaves stops editing as it loses the focus. Tab also moves on from a node that only screen readers reach.
void FocusNavigator::tab(const Target& source, bool backward) {
    std::vector<const Target*> peers;
    for (const Target& target : drawn.targets) {
        if ((target.navigable || &target == &source) && isPeer(source, target)) {
            peers.push_back(&target);
        }
    }

    // A source whose GUI was unmounted since the last frame belongs to no GUI anymore, so it has no peers to move to.
    const auto found = std::ranges::find(peers, &source);
    if (found == peers.end()) {
        return;
    }

    if (peers.size() == 1 && !source.navigable) {
        return;
    }

    const auto position = static_cast<std::size_t>(found - peers.begin());
    const Target& next = *peers[(position + (backward ? peers.size() - 1 : 1)) % peers.size()];
    ringVisible = true;
    navigated = true;
    apply(next);
    tabbedBackward = backward ? next.id : 0;

    if (next.inputable) {
        activate(next);
    }
}

// With nothing focused, Tab enters the topmost GUI with controls at its first control, or at its last one backward, so a keyboard alone reaches a GUI that focuses nothing by itself.
void FocusNavigator::enter(bool backward) {
    const auto withGui = std::ranges::find_if(drawn.targets.rbegin(), drawn.targets.rend(), [this](const Target& target) { return target.navigable && drawn.nodes[target.node].gui != nullptr; });
    if (withGui == drawn.targets.rend()) {
        return;
    }

    const Gui* gui = drawn.nodes[withGui->node].gui;
    const Target* chosen = nullptr;
    for (const Target& target : drawn.targets) {
        if (target.navigable && drawn.nodes[target.node].gui == gui && (chosen == nullptr || backward)) {
            chosen = &target;
        }
    }

    ringVisible = true;
    navigated = true;
    apply(*chosen);
    tabbedBackward = backward ? chosen->id : 0;

    if (chosen->inputable) {
        activate(*chosen);
    }
}

void FocusNavigator::apply(const Target& target) {
    requested.reset();
    tabbedBackward = 0;
    given = 0;
    readingFrom = 0;
    reveal = target.id;
    revealMoved = {};
    remember(drawn, target, focusId);
    keepControl(target, focusId);
    focusId = target.id;
    focusedGui = drawn.nodes[target.node].gui;
    focusedPane = target.pane;
    focusedBounds = target.bounds;
}

void FocusNavigator::tabFrom(TargetId item, bool backward) {
    pendingTab = {item, backward};
}

bool FocusNavigator::focusTarget(TargetId item) {
    const Target* target = find(drawn, item);
    if (target == nullptr) {
        return false;
    }

    // An item that edits keeps the keys only for itself, so the nodes around another one that takes the focus hear them.
    ringVisible = true;
    apply(*target);
    editing = activeAtEnd == item;
    hold(target);
    return true;
}

void FocusNavigator::pressTarget(TargetId item) {
    if (const Target* target = find(drawn, item)) {
        activate(*target);
    }
}

void FocusNavigator::stepTarget(TargetId item, FocusDirection direction) {
    const Target* target = find(drawn, item);
    if (target == nullptr) {
        return;
    }

    const Node& node = drawn.nodes[target->node];
    if ((node.usedDirections & toBit(direction)) != 0) {
        pendingDirection = {node.id, direction};
    }
}

// An item that takes the press of accept holds it until accept goes up.
FocusNavigator::Activation FocusNavigator::takeActivation(TargetId item, bool takesFocus) {
    if (items.isDisabled()) {
        return {};
    }

    Activation activation;
    if (activatedId == item) {
        activation.pressed = true;
        heldId = item;
        if (takesFocus) {
            requested.reset();
            focusId = item;
        }
    }

    activation.held = heldId == item;
    return activation;
}

// The target takes the activation as a press of accept in the frame it draws next, so a text field that tab reaches starts editing.
void FocusNavigator::activate(const Target& target) {
    given = 0;
    activatedId = target.id;
}

// The listener of a control outside the overlay that the control draws in, such as a card around a combo box whose list is open, hears nothing of it, as the pointer over the list is not over the card.
TargetId FocusNavigator::findListener(const Target& target) const noexcept {
    const LongPresses& found = drawn.nodes[target.node].longPresses;
    return target.overlay == found.overlay ? found.listener : 0;
}

void FocusNavigator::pressByAccept(const Target& target) {
    if (!drawn.nodes[target.node].holds || findListener(target) == 0) {
        activate(target);
        return;
    }

    acceptHold = AcceptHold{.item = target.id};
    heldId = target.id;
}

// Accept that a layer took or that the lost focus ended presses nothing, and neither does accept once the focus left the control, such as for a press of the pointer.
void FocusNavigator::followHold(const KeyState& keys) {
    if (!acceptHold) {
        return;
    }

    const Target* target = find(drawn, acceptHold->item);
    const bool released = keys.isReleased(NavigationInput::Action::Accept);
    if (target == nullptr || focusId != acceptHold->item || (!released && !keys.isDown(NavigationInput::Action::Accept))) {
        acceptHold.reset();
        heldId = 0;
        return;
    }

    if (released) {
        const bool heard = acceptHold->heard;
        acceptHold.reset();
        heldId = 0;
        if (!heard) {
            activate(*target);
        }

        return;
    }

    if (!acceptHold->heard && keys.getHeldSeconds(NavigationInput::Action::Accept) >= longPressDuration) {
        acceptHold->heard = true;
        longPressTarget(target->id);
    }
}

void FocusNavigator::longPressTarget(TargetId item) {
    const Target* target = find(drawn, item);
    if (target == nullptr) {
        return;
    }

    if (const TargetId listener = findListener(*target)) {
        longPress = std::pair{listener, target->bounds};
    } else {
        menuPressed = drawn.nodes[target->node].longPresses.menu;
    }
}

std::optional<math::Rect2D> FocusNavigator::findLongPress(TargetId node) const noexcept {
    return longPress && longPress->first == node ? std::optional(longPress->second) : std::nullopt;
}

bool FocusNavigator::offersLongPress() const noexcept {
    return !levels.empty() && (levels.back().longPresses.listener != 0 || levels.back().longPresses.menu);
}

// Cancel goes to the innermost focus scope around the focus, then to the back handler, then to the root of the GUI that holds it, or of the topmost GUI when nothing has the focus. Focus in a window of its own, such as a draggable window, leaves cancel to that window.
void FocusNavigator::cancel(const Target* source) {
    const Node* node = source != nullptr ? &drawn.nodes[source->node] : nullptr;
    if (node != nullptr) {
        if (const std::optional<std::size_t> trap = findTrap(node->scope)) {
            notify(drawn.scopes[*trap].id, Notice::Cancel);
            return;
        }
    }

    if (backHandler && backHandler()) {
        return;
    }

    if (drawn.guis.empty()) {
        return;
    }

    const Gui* gui = node != nullptr ? node->gui : drawn.guis.back().gui;
    const auto entry = std::ranges::find(drawn.guis, gui, &GuiEntry::gui);
    if (entry == drawn.guis.end() || entry->root == 0 || (source != nullptr && source->pane != entry->pane)) {
        return;
    }

    const TargetId frame = gui != nullptr && frameFinder ? findRoot(frameFinder(*gui)) : 0;
    notify(frame != 0 ? frame : entry->root, Notice::Cancel);
}

TargetId FocusNavigator::findRoot(const Gui* gui) const noexcept {
    const auto entry = std::ranges::find(drawn.guis, gui, &GuiEntry::gui);
    return gui != nullptr && entry != drawn.guis.end() ? entry->root : 0;
}

// A move into another navigation space, pane or focus scope remembers where the focus was, so it goes back there when the scope closes.
void FocusNavigator::remember(const Frame& frame, const Target& next, TargetId from) {
    const Target* current = find(drawn, from);
    if (current == nullptr || current->id == next.id) {
        return;
    }

    const bool otherSpace = !isSameSpace(drawn.nodes[current->node].gui, frame.nodes[next.node].gui);
    const bool otherPane = current->pane != next.pane;
    if (!otherSpace && !otherPane && getTrapId(drawn, *current) == getTrapId(frame, next)) {
        return;
    }

    std::erase(history, current->id);
    history.push_back(current->id);
    if (history.size() > kHistoryLimit) {
        history.erase(history.begin());
    }
}

// A move from a control into a play area keeps the control, where `uiFocus` takes the focus back.
void FocusNavigator::keepControl(const Target& next, TargetId from) {
    const Target* current = find(drawn, from);
    if (next.play && current != nullptr && !current->play) {
        returnControl = current->id;
    }
}

// Lost focus goes back to where it was before it entered the scope that closed, for players who navigate. A pointer player simply loses it, so a key that also plays the game never presses a control nobody chose.
void FocusNavigator::restore() {
    while (ringVisible && !history.empty()) {
        const TargetId item = history.back();
        history.pop_back();

        if (const Target* target = find(drawn, item)) {
            focusId = target->id;
            revealNext = target->id;
            return;
        }
    }

    focusId = 0;
}

// A control that went away while its GUI still draws, such as a button that its own press disabled, hands the focus of a player who navigates to the control of the GUI nearest to where it was, or of the GUIs that share the focus for null, since no direction starts from nothing.
void FocusNavigator::focusNearest(const Gui* gui, const math::Rect2D& from) {
    if (!ringVisible) {
        return;
    }

    const math::Vec2 place = from.getCenter();
    const Target* nearest = nullptr;
    float closest = std::numeric_limits<float>::max();
    for (const Target& target : drawn.targets) {
        const Gui* own = drawn.nodes[target.node].gui;
        const bool reachable = gui != nullptr ? own == gui : own != nullptr && own->hasSharedFocus();
        if (target.play || !target.navigable || !reachable) {
            continue;
        }

        const float distance = math::Vec2::distanceSquared(place, target.bounds.getCenter());
        if (distance < closest) {
            closest = distance;
            nearest = &target;
        }
    }

    if (nearest != nullptr) {
        focusId = nearest->id;
        revealNext = nearest->id;
    }
}

// The first control waits until the GUI draws its controls, such as once the screen that brings it stands still, and until the player navigates, such as one of a mouse who takes the gamepad later. A focus that went elsewhere meanwhile stays there.
void FocusNavigator::enterSought() {
    const bool navigates = ringVisible || lastInput == input::InputDevice::Gamepad || !pointerAvailable;
    if (sought == nullptr || !navigates || !hasTargets(sought)) {
        return;
    }

    const Gui* gui = std::exchange(sought, nullptr);
    if (find(drawn, focusId) != nullptr) {
        return;
    }

    const auto first = std::ranges::find_if(drawn.targets, [this, gui](const Target& target) { return target.navigable && drawn.nodes[target.node].gui == gui; });
    if (first != drawn.targets.end()) {
        focusId = first->id;
        given = first->id;
        ringVisible = true;

        // A control below what the screen shows, such as the button that ends a page of text, waits there, so the screen opens at its start and the directions read down to it.
        if (first->shown) {
            revealNext = first->id;
        } else {
            readingFrom = first->id;
        }
    }
}

bool FocusNavigator::hasTargets(const Gui* gui) const noexcept {
    return std::ranges::any_of(drawn.targets, [this, gui](const Target& target) { return drawn.nodes[target.node].gui == gui; });
}

// A GUI that draws its controls again gives the focus back to the control it parked. While the focus is elsewhere, such as in a sheet that still slides away over it, the control waits as the first place that the focus came from.
void FocusNavigator::unpark() {
    for (auto entry = parked.begin(); entry != parked.end();) {
        if (!hasTargets(entry->first)) {
            ++entry;
            continue;
        }

        const Target* target = find(drawn, entry->second);
        if (target != nullptr && find(drawn, focusId) == nullptr) {
            focusId = target->id;
            revealNext = target->id;
        } else if (target != nullptr && target->id != focusId && history.size() < kHistoryLimit && std::ranges::find(history, target->id) == history.end()) {
            history.insert(history.begin(), target->id);
        }

        entry = parked.erase(entry);
    }
}

// The overlay on top takes the focus when it opens, on its first control that the directions reach, unless a control of its own took it as it drew.
void FocusNavigator::focusOverlay() {
    const std::optional<TargetId> top = overlays.getTop();
    if (!top) {
        return;
    }

    const Target* focused = find(drawn, focusId);
    if (focused != nullptr && focused->overlay == *top) {
        return;
    }

    const auto first = std::ranges::find_if(drawn.targets, [&top](const Target& target) { return target.overlay == *top && target.navigable; });
    if (first != drawn.targets.end()) {
        remember(drawn, *first, focusId);
        focusId = first->id;
    }
}

void FocusNavigator::notify(TargetId node, Notice notice) {
    notices.emplace_back(node, notice);
}

} // namespace haylen::ui
