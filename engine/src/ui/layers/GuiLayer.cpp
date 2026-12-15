#include "haylen/ui/layers/GuiLayer.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <utility>

#include "haylen/ui/Component.hpp"
#include "haylen/ui/DisplayList.hpp"
#include "haylen/ui/input/InputContext.hpp"
#include "ui/layers/ImGuiLayer.hpp"

namespace haylen::ui {

GuiLayer::GuiLayer(ImGuiLayer& imguiLayer) : below(imguiLayer) {
    decisions.reserve(kKeptDecisions);
}

void GuiLayer::configure(float pointsPerUnit, float longPressDuration) noexcept {
    arena.setPointsPerUnit(pointsPerUnit);
    arena.setLongPressDuration(longPressDuration);
}

void GuiLayer::beginShowing() noexcept {
    shown.clear();
}

void GuiLayer::show(const std::shared_ptr<Gui>& gui, const std::optional<math::Rect>& clip, bool inert) {
    shown.push_back({.gui = gui, .clip = clip, .inert = inert});
}

// A node that stopped drawing, because it or its GUI hid, hears that its pointer was cancelled and holds it no longer, so a hidden control never keeps a finger.
void GuiLayer::endShowing(std::uint64_t frame) {
    for (Press& record : presses) {
        if (!record.active || record.holder.isEmpty()) {
            continue;
        }

        const std::shared_ptr<Gui> gui = record.holder.gui.lock();
        const Component* node = gui ? gui->findNode(record.holder.node) : nullptr;
        if (node != nullptr && node->getDrawnFrame() == frame) {
            continue;
        }

        const PointerEvent cancel{.id = record.id, .kind = PointerEvent::Kind::Cancel, .device = record.device};
        static_cast<void>(deliver(record.holder, cancel));
        record.holder = {};
        record.slides = false;
    }
}

void GuiLayer::advance(double seconds) {
    arena.advance(seconds);
    collectDecisions(seconds);
}

// The mouse that Dear ImGui follows answers through its own layer, so this layer uses the mouse only while a node holds its press.
bool GuiLayer::isUsingPointer(bool) const {
    return std::ranges::any_of(presses, [](const Press& record) { return record.active && record.native && record.device == PointerEvent::Device::Mouse; });
}

// A press that a node holds is the UI's, and a press that this layer took for Dear ImGui is the UI's unless it landed on a play area.
bool GuiLayer::isUsingPress(const PointerEvent& down) const {
    const bool native = std::ranges::any_of(presses, [&down](const Press& record) { return record.active && record.native && record.device == down.device && record.id == down.id; });
    return native || below.isUsingPress(down);
}

bool GuiLayer::isAnimating() const {
    return arena.isWaiting();
}

void GuiLayer::reset() noexcept {
    arena.reset();
    shown.clear();
    presses.fill(Press{});
    hovers.fill(Hover{});
    decisions.clear();
}

bool GuiLayer::handlePointer(const PointerEvent& event) {
    switch (event.kind) {
    case PointerEvent::Kind::Down:
        return press(event);
    case PointerEvent::Kind::Move:
        return move(event);
    case PointerEvent::Kind::Up:
    case PointerEvent::Kind::Cancel:
        return end(event);
    case PointerEvent::Kind::Wheel:
        return passOn(event);
    case PointerEvent::Kind::Enter:
        return false;
    case PointerEvent::Kind::Leave:
        break;
    }

    // Dear ImGui heard the moves of a pointer that this layer took, so it hears the pointer leave from this layer too.
    Hover* record = findHover(event.device, event.id);
    if (record == nullptr) {
        return false;
    }

    const bool taken = record->taken;
    leaveHover(*record, event);
    if (taken) {
        below.feed(event);
    }

    return false;
}

// The GUIs lie from the bottom, so the topmost GUI that a point reaches inside its clip is the one the person saw there. A GUI without input, such as one under a presentation, lets the pointer through.
std::optional<GuiLayer::Hit> GuiLayer::findHit(math::Vec2 point) const {
    for (auto place = shown.rbegin(); place != shown.rend(); ++place) {
        if (place->inert || (place->clip && !place->clip->contains(point))) {
            continue;
        }

        std::shared_ptr<Gui> gui = place->gui.lock();
        if (!gui) {
            continue;
        }

        if (const std::optional<std::size_t> entry = gui->getDisplayList().hitTest(point)) {
            return Hit{.gui = std::move(gui), .entry = *entry};
        }
    }

    return std::nullopt;
}

GuiLayer::Press* GuiLayer::findPress(PointerEvent::Device device, std::uint64_t id) noexcept {
    const auto found = std::ranges::find_if(presses, [device, id](const Press& record) { return record.active && record.device == device && record.id == id; });
    return found != presses.end() ? &*found : nullptr;
}

GuiLayer::Hover* GuiLayer::findHover(PointerEvent::Device device, std::uint64_t id) noexcept {
    const auto found = std::ranges::find_if(hovers, [device, id](const Hover& record) { return record.active && record.device == device && record.id == id; });
    return found != hovers.end() ? &*found : nullptr;
}

GuiLayer::Target GuiLayer::findSlideTarget(const PointerEvent& event) const {
    const std::optional<Hit> hit = findHit(event.position);
    if (!hit) {
        return {};
    }

    const std::span<const DisplayList::Entry> entries = hit->gui->getDisplayList().getEntries();
    for (auto index = static_cast<std::int32_t>(hit->entry); index != DisplayList::kNone; index = entries[static_cast<std::size_t>(index)].parent) {
        const DisplayList::Entry& entry = entries[static_cast<std::size_t>(index)];
        const Component* node = entry.enabled ? hit->gui->findNode(entry.node) : nullptr;
        if (node != nullptr && node->getGestureInterest(event).slideIn) {
            return {.gui = hit->gui, .node = entry.node};
        }
    }

    return {};
}

std::size_t GuiLayer::addMembers(const GestureInterest& interest, NodeHandle node, std::size_t count) {
    using Gesture = GestureArena::Gesture;
    const std::array<std::pair<bool, Gesture>, GestureArena::kGestureCount> wanted{{
        {interest.claim, Gesture::Claim},
        {interest.tap, Gesture::Tap},
        {interest.longPress, Gesture::LongPress},
        {interest.dragSource, Gesture::DragSource},
        {interest.scrollsHorizontally, Gesture::ScrollHorizontal},
        {interest.scrollsVertically, Gesture::ScrollVertical},
    }};

    for (const auto& [wants, gesture] : wanted) {
        if (!wants || count == members.size()) {
            continue;
        }

        const bool scroll = gesture == Gesture::ScrollHorizontal || gesture == Gesture::ScrollVertical;
        members[count] = {.gesture = gesture, .gliding = scroll && interest.gliding};
        memberNodes[count] = node;
        ++count;
    }

    return count;
}

// A press opens the arena of its pointer with what the nodes under it want, from the innermost node out, where a node inside a disabled one wants nothing. A node that claims the pointer holds it from now on, and every other press goes to Dear ImGui where it drew, or to the game where it did not.
bool GuiLayer::press(const PointerEvent& event) {
    Press* found = findPress(event.device, event.id);
    if (found == nullptr) {
        const auto free = std::ranges::find_if(presses, [](const Press& record) { return !record.active; });
        found = free != presses.end() ? &*free : nullptr;
    }

    if (found == nullptr) {
        return passOn(event);
    }

    Press& record = *found;
    record = Press{.active = true, .device = event.device, .id = event.id};
    std::size_t count = 0;
    const std::optional<Hit> hit = findHit(event.position);
    if (hit) {
        record.gui = hit->gui;
        const std::span<const DisplayList::Entry> entries = hit->gui->getDisplayList().getEntries();
        for (auto index = static_cast<std::int32_t>(hit->entry); index != DisplayList::kNone; index = entries[static_cast<std::size_t>(index)].parent) {
            const DisplayList::Entry& entry = entries[static_cast<std::size_t>(index)];
            const Component* node = entry.enabled ? hit->gui->findNode(entry.node) : nullptr;
            if (node != nullptr) {
                count = addMembers(node->getGestureInterest(event), entry.node, count);
            }
        }
    }

    std::copy_n(memberNodes.begin(), count, record.members.begin());
    record.memberCount = count;
    arena.open(event, std::span(members.data(), count));

    const std::optional<std::size_t> winner = arena.getWinner(event.device, event.id);
    const bool claimed = winner && members[*winner].gesture == GestureArena::Gesture::Claim;
    collectDecisions(event.time);
    if (!claimed || !hit) {
        record.taken = below.hitTest(event.position);
        if (record.taken) {
            below.feed(event);
        }

        return record.taken;
    }

    record.taken = true;
    record.native = true;
    record.holder = {.gui = hit->gui, .node = record.members[*winner]};
    const Component* holder = hit->gui->findNode(record.holder.node);
    record.slides = holder != nullptr && holder->getGestureInterest(event).slideIn;
    if (!deliver(record.holder, event)) {
        record.holder = {};
        record.slides = false;
    }

    return true;
}

bool GuiLayer::move(const PointerEvent& event) {
    Press* record = findPress(event.device, event.id);
    if (record == nullptr) {
        const bool taken = passOn(event);
        hover(event, taken);
        return taken;
    }

    arena.move(event);
    collectDecisions(event.time);
    slide(*record, event);
    if (!record->holder.isEmpty()) {
        if (!deliver(record->holder, event)) {
            record->holder = {};
            record->slides = false;
        }

        return record->taken;
    }

    if (record->taken && !record->native) {
        below.feed(event);
    }

    return record->taken;
}

bool GuiLayer::end(const PointerEvent& event) {
    Press* record = findPress(event.device, event.id);
    if (record == nullptr) {
        return false;
    }

    arena.close(event);
    collectDecisions(event.time);
    const bool taken = record->taken;
    if (!record->holder.isEmpty()) {
        static_cast<void>(deliver(record->holder, event));
    } else if (taken && !record->native) {
        below.feed(event);
    }

    *record = Press{};
    return taken;
}

bool GuiLayer::passOn(const PointerEvent& event) {
    if (!below.hitTest(event.position)) {
        return false;
    }

    below.feed(event);
    return true;
}

// A pointer that a node claimed stays with it wherever it moves, while a pointer that a node holds as a sliding pointer, or that no node holds, goes to the node under it that takes sliding pointers, and Dear ImGui hears no more of a pointer that it held once a node takes it.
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

    if (record.taken && !record.native) {
        below.feed(cancel);
    }

    record.native = true;
    PointerEvent down = event;
    down.kind = PointerEvent::Kind::Down;
    if (!deliver(next, down)) {
        record.holder = {};
        record.slides = false;
    }
}

bool GuiLayer::deliver(const Target& target, const PointerEvent& event) {
    const std::shared_ptr<Gui> gui = target.gui.lock();
    Component* node = gui ? gui->findNode(target.node) : nullptr;
    if (node == nullptr) {
        return false;
    }

    InputContext input(*gui);
    node->handlePointer(input, event);
    return !input.isReleased();
}

// The nodes the pointer was over and is over share their outer nodes, which hear nothing, so the nodes it left hear it leave from the innermost out and the nodes it reached hear it enter from the outermost in.
void GuiLayer::hover(const PointerEvent& event, bool taken) {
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
    std::size_t depth = 0;
    std::shared_ptr<Gui> gui;
    if (const std::optional<Hit> hit = findHit(event.position)) {
        gui = hit->gui;
        const std::span<const DisplayList::Entry> entries = gui->getDisplayList().getEntries();
        for (auto index = static_cast<std::int32_t>(hit->entry); index != DisplayList::kNone && depth < path.size(); index = entries[static_cast<std::size_t>(index)].parent) {
            const NodeHandle node = entries[static_cast<std::size_t>(index)].node;
            if (!node.isNull()) {
                path[depth++] = node;
            }
        }
    }

    const std::shared_ptr<Gui> previous = record->gui.lock();
    std::size_t shared = 0;
    if (previous == gui) {
        while (shared < depth && shared < record->depth && path[depth - 1 - shared] == record->path[record->depth - 1 - shared]) {
            ++shared;
        }
    }

    PointerEvent notice = event;
    notice.kind = PointerEvent::Kind::Leave;
    for (std::size_t index = 0; index + shared < record->depth; ++index) {
        static_cast<void>(deliver({.gui = record->gui, .node = record->path[index]}, notice));
    }

    notice.kind = PointerEvent::Kind::Enter;
    for (std::size_t index = depth - shared; index > 0; --index) {
        static_cast<void>(deliver({.gui = gui, .node = path[index - 1]}, notice));
    }

    record->gui = gui;
    std::copy_n(path.begin(), depth, record->path.begin());
    record->depth = depth;
}

void GuiLayer::leaveHover(Hover& record, const PointerEvent& event) {
    PointerEvent notice = event;
    notice.kind = PointerEvent::Kind::Leave;
    for (std::size_t index = 0; index < record.depth; ++index) {
        static_cast<void>(deliver({.gui = record.gui, .node = record.path[index]}, notice));
    }

    record = Hover{};
}

// Only the presses on a GUI are kept, so the presses that the game takes never fill the decisions.
void GuiLayer::collectDecisions(double time) {
    for (const GestureArena::Decision& made : arena.getDecisions()) {
        const Press* record = findPress(made.device, made.pointer);
        if (record == nullptr || record->gui.expired()) {
            continue;
        }

        const NodeHandle node = made.winner && *made.winner < record->memberCount ? record->members[*made.winner] : NodeHandle{};
        if (decisions.size() == kKeptDecisions) {
            decisions.erase(decisions.begin());
        }

        decisions.push_back({.arena = made, .gui = record->gui, .node = node, .time = time});
    }

    arena.clearDecisions();
}

} // namespace haylen::ui
