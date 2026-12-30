#include "haylen/ui/DisplayList.hpp"

#include <algorithm>
#include <limits>

namespace haylen::ui {

void DisplayList::begin() noexcept {
    clear();
}

void DisplayList::enter(const Node& node) {
    const std::int32_t parent = openEntries.empty() ? kNone : openEntries.back();
    const std::int32_t clip = findOpenClip(node.pane);
    bool ignoresPointer = node.ignoresPointer;
    bool enabled = node.enabled;
    if (parent != kNone) {
        const Entry& outer = entries[static_cast<std::size_t>(parent)];
        ignoresPointer = ignoresPointer || outer.ignoresPointer;
        enabled = enabled && outer.enabled;
    }

    openEntries.push_back(static_cast<std::int32_t>(entries.size()));
    entries.push_back({.node = node.handle, .parent = parent, .clip = clip, .rect = node.rect, .pane = node.pane, .coverage = node.coverage, .ignoresPointer = ignoresPointer, .enabled = enabled, .part = node.part, .claims = node.claims, .touchTarget = node.touchTarget, .polygon = node.polygon, .clipsContent = node.clipsContent});
}

void DisplayList::leave() noexcept {
    if (!openEntries.empty()) {
        openEntries.pop_back();
    }
}

// A clip keeps only what it shares with the clips around it in its pane, so a hit test checks one rectangle for every node.
void DisplayList::pushClip(const math::Rect2D& rect, std::optional<Panes::Id> pane) {
    math::Rect2D shown = rect;
    if (const std::int32_t outer = findOpenClip(pane); outer != kNone) {
        shown = clips[static_cast<std::size_t>(outer)].rect.intersection(rect);
    }

    openClips.push_back(static_cast<std::int32_t>(clips.size()));
    clips.push_back({.rect = shown, .pane = pane});
}

std::int32_t DisplayList::findOpenClip(std::optional<Panes::Id> pane) const noexcept {
    for (auto open = openClips.rbegin(); open != openClips.rend(); ++open) {
        if (clips[static_cast<std::size_t>(*open)].pane == pane) {
            return *open;
        }
    }

    return kNone;
}

void DisplayList::popClip() noexcept {
    if (!openClips.empty()) {
        openClips.pop_back();
    }
}

void DisplayList::clear() noexcept {
    entries.clear();
    clips.clear();
    openEntries.clear();
    openClips.clear();
}

bool DisplayList::isInsideClip(const Entry& entry, math::Vec2 point) const noexcept {
    return entry.clip == kNone || clips[static_cast<std::size_t>(entry.clip)].rect.contains(point);
}

// A pane of its own, such as a popup, lies outside the polygon of the node that opened it.
bool DisplayList::isInsidePolygons(const Entry& entry, math::Vec2 point) const {
    if (entry.polygon != nullptr && !entry.polygon->contains(entry.rect, point)) {
        return false;
    }

    for (std::int32_t index = entry.parent; index != kNone;) {
        const Entry& outer = entries[static_cast<std::size_t>(index)];
        const bool cuts = outer.pane == entry.pane && (outer.clipsContent || outer.node == entry.node);
        if (cuts && outer.polygon != nullptr && !outer.polygon->contains(outer.rect, point)) {
            return false;
        }

        index = outer.parent;
    }

    return true;
}

math::Rect2D DisplayList::getShownRect(const Entry& entry) const noexcept {
    return entry.clip == kNone ? entry.rect : clips[static_cast<std::size_t>(entry.clip)].rect.intersection(entry.rect);
}

// The list lies in paint order, so the last entry that takes the point is the one the person saw on top.
std::optional<std::size_t> DisplayList::hitTest(math::Vec2 point, std::optional<Panes::Id> pane) const {
    return findCovering(point, pane, [](const Entry&) { return false; });
}

std::optional<std::size_t> DisplayList::findCovering(math::Vec2 point, std::optional<Panes::Id> pane, core::FunctionRef<bool(const Entry&)> wanted) const {
    for (std::size_t index = entries.size(); index > 0; --index) {
        const Entry& entry = entries[index - 1];
        const bool covers = entry.pane == pane && !entry.ignoresPointer && entry.rect.contains(point);
        if (!covers || (entry.coverage == PointerCoverage::Pass && !wanted(entry)) || !isInsideClip(entry, point) || !isInsidePolygons(entry, point)) {
            continue;
        }

        return index - 1;
    }

    return std::nullopt;
}

bool DisplayList::isInside(std::size_t index, std::size_t outer) const noexcept {
    std::int32_t around = entries[index].parent;
    while (around > static_cast<std::int32_t>(outer)) {
        around = entries[static_cast<std::size_t>(around)].parent;
    }

    return around == static_cast<std::int32_t>(outer);
}

std::optional<float> DisplayList::findTouchDistance(const math::Rect2D& rect, float side, math::Vec2 point) noexcept {
    const math::Vec2 size = math::Vec2::max(rect.getSize(), {side, side});
    if (rect.isEmpty() || size == rect.getSize() || !math::Rect2D::fromCenter(rect.getCenter(), size).contains(point)) {
        return std::nullopt;
    }

    return (point - rect.clamp(point)).getLengthSquared();
}

std::size_t DisplayList::findNearestPart(std::size_t node, math::Vec2 point) const {
    const Entry& entry = entries[node];
    const math::Rect2D shown = getShownRect(entry);
    const float inset = std::min({kEdgeInset, shown.width * 0.5F, shown.height * 0.5F});
    const std::optional<std::size_t> inner = hitTest(shown.expanded(-inset).clamp(point), entry.pane);
    return inner && isInside(*inner, node) ? *inner : node;
}

// The list lies in paint order, so of two nodes as near as each other the one on top takes the finger.
std::optional<std::size_t> DisplayList::findNear(math::Vec2 point, std::optional<Panes::Id> pane, std::optional<std::size_t> covering, float side, core::FunctionRef<bool(const Entry&)> presses) const {
    const bool held = covering && presses(entries[*covering]);
    const std::size_t end = covering ? *covering + 1 : 0;
    std::optional<std::size_t> nearest;
    float least = std::numeric_limits<float>::max();
    for (std::size_t index = entries.size(); index > end; --index) {
        const Entry& entry = entries[index - 1];
        const bool pressable = entry.pane == pane && entry.coverage == PointerCoverage::Take && entry.enabled && !entry.ignoresPointer && entry.part == 0;
        if (!pressable || !isInsideClip(entry, point)) {
            continue;
        }

        const std::optional<float> distance = findTouchDistance(getShownRect(entry), entry.touchTarget.value_or(side), point);
        if (!distance || *distance >= least || (held && !isInside(index - 1, *covering)) || !presses(entry)) {
            continue;
        }

        nearest = index - 1;
        least = *distance;
    }

    return nearest ? std::optional(findNearestPart(*nearest, point)) : std::nullopt;
}

std::optional<std::size_t> DisplayList::hitTest(math::Vec2 point) const {
    if (entries.empty()) {
        return std::nullopt;
    }

    const std::optional<Panes::Id> own = entries.front().pane;
    for (std::size_t index = entries.size(); index > 0; --index) {
        const Entry& entry = entries[index - 1];
        if (entry.pane == own || !entry.rect.contains(point)) {
            continue;
        }

        if (const std::optional<std::size_t> found = hitTest(point, entry.pane)) {
            return found;
        }
    }

    return hitTest(point, own);
}

} // namespace haylen::ui
