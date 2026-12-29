#include "haylen/ui/input/GestureArena.hpp"

#include <algorithm>
#include <cmath>
#include <functional>

namespace haylen::ui {

void GestureArena::setPointsPerUnit(float value) noexcept {
    if (value > 0.0F) {
        pointsPerUnit = value;
    }
}

GestureArena::Arena* GestureArena::find(PointerEvent::Device device, std::uint64_t pointer) noexcept {
    const auto found = std::ranges::find_if(arenas, [device, pointer](const Arena& arena) { return arena.open && arena.device == device && arena.pointer == pointer; });
    return found != arenas.end() ? &*found : nullptr;
}

const GestureArena::Arena* GestureArena::find(PointerEvent::Device device, std::uint64_t pointer) const noexcept {
    const auto found = std::ranges::find_if(arenas, [device, pointer](const Arena& arena) { return arena.open && arena.device == device && arena.pointer == pointer; });
    return found != arenas.end() ? &*found : nullptr;
}

std::optional<std::size_t> GestureArena::findAlive(const Arena& arena, std::initializer_list<Gesture> gestures) noexcept {
    for (std::size_t index = 0; index < arena.count; ++index) {
        if (arena.alive[index] && std::ranges::find(gestures, arena.members[index].gesture) != gestures.end()) {
            return index;
        }
    }

    return std::nullopt;
}

// The travel goes along the axis of an area or a surface once it reaches the slop along that axis and goes farther along it than across it.
std::optional<std::size_t> GestureArena::findAxis(const Arena& arena, math::Vec2 travel) const noexcept {
    const float slop = getSlop();
    for (std::size_t index = 0; index < arena.count; ++index) {
        const Gesture gesture = arena.members[index].gesture;
        if (!arena.alive[index] || !isAxis(gesture)) {
            continue;
        }

        const bool horizontal = gesture == Gesture::ScrollHorizontal || gesture == Gesture::PanHorizontal;
        const float way = horizontal ? travel.x : travel.y;
        const float along = std::fabs(way);
        const float across = std::fabs(horizontal ? travel.y : travel.x);
        const bool toward = arena.members[index].side == 0 || (way > 0.0F) == (arena.members[index].side > 0);
        if (toward && along >= slop && along > across) {
            return index;
        }
    }

    return std::nullopt;
}

std::optional<std::size_t> GestureArena::findSwipe(const Arena& arena, math::Vec2 travel) const noexcept {
    const bool travelled = std::max(std::fabs(travel.x), std::fabs(travel.y)) >= getSlop();
    return travelled ? findAlive(arena, {Gesture::Swipe}) : std::nullopt;
}

// A source that the mouse drags keeps it from the long presses around it, so a drag that starts after a rest still drags.
std::optional<std::size_t> GestureArena::findHeld(const Arena& arena) noexcept {
    const std::optional<std::size_t> held = findAlive(arena, {Gesture::LongPress, Gesture::DragSource});
    const bool waits = held && (arena.finger || arena.members[*held].gesture == Gesture::LongPress || arena.members[*held].rests);
    return waits ? held : std::nullopt;
}

bool GestureArena::isAxis(Gesture gesture) noexcept {
    return gesture == Gesture::ScrollHorizontal || gesture == Gesture::ScrollVertical || gesture == Gesture::PanHorizontal || gesture == Gesture::PanVertical;
}

bool GestureArena::isPress(Gesture gesture) noexcept {
    return gesture == Gesture::Tap || gesture == Gesture::LongPress || gesture == Gesture::DragSource;
}

void GestureArena::cancelPresses(Arena& arena) {
    for (std::size_t index = 0; index < arena.count; ++index) {
        const Gesture gesture = arena.members[index].gesture;
        if (isPress(gesture) || gesture == Gesture::Swipe) {
            arena.alive[index] = false;
        }
    }

    if (!std::ranges::any_of(std::span(arena.alive.data(), arena.count), std::identity{})) {
        decide(arena, std::nullopt, Reason::Cancelled);
    }
}

void GestureArena::decide(Arena& arena, std::optional<std::size_t> winner, Reason reason) {
    arena.decided = true;
    arena.winner = winner;
    std::ranges::fill(arena.alive, false);
    if (winner) {
        arena.alive[*winner] = true;
    }

    // One call ends at most one arena of each pointer, so the decisions of a call always fit.
    if (decisionCount == decisions.size()) {
        return;
    }

    decisions[decisionCount++] = {.pointer = arena.pointer, .device = arena.device, .winner = winner, .gesture = winner ? arena.members[*winner].gesture : Gesture::Tap, .reason = reason};
}

// A finger shares the screen with every other finger whose arena is open and was not won by a claim, since a control that claims its finger leaves the screen to the others.
void GestureArena::shareFingers() {
    std::size_t sharing = 0;
    for (const Arena& arena : arenas) {
        const bool claimed = arena.decided && arena.winner && arena.members[*arena.winner].gesture == Gesture::Claim;
        if (arena.open && arena.device == PointerEvent::Device::Touch && !claimed) {
            ++sharing;
        }
    }

    if (sharing < 2) {
        return;
    }

    for (Arena& arena : arenas) {
        if (arena.open && arena.device == PointerEvent::Device::Touch && !arena.decided) {
            cancelPresses(arena);
        }
    }
}

// Only a finger and a pen that scrolls as one drag the content of an area, so the areas are out of the arena of the mouse and a precise pen from the start, and a pinch wins only through `pinch`, while every member keeps its place among the members the arena opened with.
GestureArena::Arena* GestureArena::start(const PointerEvent& down, std::span<const Member> members) {
    if (Arena* stale = find(down.device, down.id)) {
        stale->open = false;
    }

    const auto free = std::ranges::find_if(arenas, [](const Arena& arena) { return !arena.open; });
    if (free == arenas.end()) {
        return nullptr;
    }

    Arena& arena = *free;
    const bool finger = down.isFingerLike();
    arena = Arena{.open = true, .finger = finger, .pointer = down.id, .device = down.device, .start = down.position, .started = down.time};
    for (const Member& member : members.first(std::min(members.size(), kMaxMembers))) {
        const bool scroll = member.gesture == Gesture::ScrollHorizontal || member.gesture == Gesture::ScrollVertical;
        arena.members[arena.count] = member;
        arena.alive[arena.count] = (finger || !scroll) && member.gesture != Gesture::Pinch;
        ++arena.count;
    }

    return &arena;
}

void GestureArena::open(const PointerEvent& down, std::span<const Member> members) {
    Arena* started = start(down, members);
    if (started == nullptr) {
        return;
    }

    Arena& arena = *started;
    const bool finger = arena.finger;

    // A control that claims the finger takes it before it shares the screen with the others, so it never cancels their presses.
    if (const std::optional<std::size_t> claim = findAlive(arena, {Gesture::Claim})) {
        decide(arena, claim, Reason::Claimed);
        return;
    }

    if (finger) {
        shareFingers();
    }

    if (arena.decided) {
        return;
    }

    for (std::size_t index = 0; finger && index < arena.count; ++index) {
        if (arena.alive[index] && arena.members[index].gliding) {
            decide(arena, index, Reason::Caught);
            return;
        }
    }

    if (!std::ranges::any_of(std::span(arena.alive.data(), arena.count), std::identity{})) {
        decide(arena, std::nullopt, Reason::Unwanted);
    }
}

void GestureArena::pinch(const PointerEvent& down, std::span<const Member> members, std::size_t member, std::uint64_t partner, std::size_t partnerMember) {
    Arena* started = start(down, members);
    if (started == nullptr || member >= started->count) {
        return;
    }

    decide(*started, member, Reason::Pinched);
    Arena* held = find(PointerEvent::Device::Touch, partner);
    if (held != nullptr && !held->decided && partnerMember < held->count) {
        decide(*held, partnerMember, Reason::Pinched);
    }
}

void GestureArena::move(const PointerEvent& event) {
    Arena* arena = find(event.device, event.id);
    if (arena == nullptr || arena->decided) {
        return;
    }

    const math::Vec2 travel = event.position - arena->start;
    const float slop = getSlop();
    arena->travelled = arena->travelled || travel.getLengthSquared() >= slop * slop;
    if (const std::optional<std::size_t> axis = findAxis(*arena, travel)) {
        decide(*arena, axis, Reason::Slop);
        return;
    }

    if (!arena->travelled) {
        return;
    }

    const bool finger = arena->finger;
    if (const std::optional<std::size_t> source = findAlive(*arena, {Gesture::DragSource}); source && !finger) {
        decide(*arena, source, Reason::Slop);
        return;
    }

    // The areas and the surfaces had the first word on the way that the pointer took, so what is left of it is a swipe.
    if (const std::optional<std::size_t> swipe = findSwipe(*arena, travel)) {
        decide(*arena, swipe, Reason::Slop);
        return;
    }

    // A finger that travels presses nothing, while the mouse and a precise pen keep their press, so a release back over the control still taps it. Nothing that travelled is a long press.
    for (std::size_t index = 0; index < arena->count; ++index) {
        const Gesture gesture = arena->members[index].gesture;
        if (gesture == Gesture::LongPress || (finger && isPress(gesture))) {
            arena->alive[index] = false;
        }
    }

    if (!std::ranges::any_of(std::span(arena->alive.data(), arena->count), std::identity{})) {
        decide(*arena, std::nullopt, Reason::Cancelled);
    }
}

void GestureArena::close(const PointerEvent& event) {
    Arena* arena = find(event.device, event.id);
    if (arena == nullptr) {
        return;
    }

    if (!arena->decided && event.kind != PointerEvent::Kind::Up) {
        decide(*arena, std::nullopt, Reason::Cancelled);
    } else if (!arena->decided) {
        // A flick that lifts past the slop before its area took it still gives the area the finger, so its content flings on.
        const math::Vec2 travel = event.position - arena->start;
        const std::optional<std::size_t> axis = findAxis(*arena, travel);
        const std::optional<std::size_t> swipe = findSwipe(*arena, travel);
        const std::optional<std::size_t> tap = findAlive(*arena, {Gesture::Tap});
        if (axis) {
            decide(*arena, axis, Reason::Slop);
        } else if (swipe) {
            decide(*arena, swipe, Reason::Slop);
        } else {
            decide(*arena, tap, Reason::Released);
        }
    }

    arena->open = false;
}

void GestureArena::advance(double seconds) {
    for (Arena& arena : arenas) {
        if (!arena.open || arena.decided || arena.travelled || seconds - arena.started < static_cast<double>(longPressDuration)) {
            continue;
        }

        if (const std::optional<std::size_t> held = findHeld(arena)) {
            decide(arena, held, Reason::LongPress);
        }
    }
}

bool GestureArena::isUndecided(PointerEvent::Device device, std::uint64_t pointer) const noexcept {
    const Arena* arena = find(device, pointer);
    return arena != nullptr && !arena->decided;
}

std::optional<std::size_t> GestureArena::getWinner(PointerEvent::Device device, std::uint64_t pointer) const noexcept {
    const Arena* arena = find(device, pointer);
    return arena != nullptr ? arena->winner : std::nullopt;
}

bool GestureArena::isWaiting() const noexcept {
    for (const Arena& arena : arenas) {
        if (!arena.open || arena.decided || arena.travelled) {
            continue;
        }

        if (findHeld(arena)) {
            return true;
        }
    }

    return false;
}

void GestureArena::reset() noexcept {
    std::ranges::fill(arenas, Arena{});
    decisionCount = 0;
}

} // namespace haylen::ui
