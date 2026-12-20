#include "haylen/ui/DisplayList.hpp"

namespace haylen::ui {

void DisplayList::begin() noexcept {
    clear();
}

void DisplayList::enter(const Node& node) {
    const std::int32_t parent = openEntries.empty() ? kNone : openEntries.back();
    const std::int32_t clip = findOpenClip(node.window);
    bool ignoresPointer = node.ignoresPointer;
    bool enabled = node.enabled;
    if (parent != kNone) {
        const Entry& outer = entries[static_cast<std::size_t>(parent)];
        ignoresPointer = ignoresPointer || outer.ignoresPointer;
        enabled = enabled && outer.enabled;
    }

    openEntries.push_back(static_cast<std::int32_t>(entries.size()));
    entries.push_back({.node = node.handle, .parent = parent, .clip = clip, .rect = node.rect, .window = node.window, .coverage = node.coverage, .ignoresPointer = ignoresPointer, .enabled = enabled, .part = node.part, .claims = node.claims});
}

void DisplayList::leave() noexcept {
    if (!openEntries.empty()) {
        openEntries.pop_back();
    }
}

// A clip keeps only what it shares with the clips around it in its window, so a hit test checks one rectangle for every node.
void DisplayList::pushClip(const math::Rect& rect, std::uint32_t window) {
    math::Rect shown = rect;
    if (const std::int32_t outer = findOpenClip(window); outer != kNone) {
        shown = clips[static_cast<std::size_t>(outer)].rect.intersection(rect);
    }

    openClips.push_back(static_cast<std::int32_t>(clips.size()));
    clips.push_back({.rect = shown, .window = window});
}

std::int32_t DisplayList::findOpenClip(std::uint32_t window) const noexcept {
    for (auto open = openClips.rbegin(); open != openClips.rend(); ++open) {
        if (clips[static_cast<std::size_t>(*open)].window == window) {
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

// The list lies in paint order, so the last entry that takes the point is the one the person saw on top.
std::optional<std::size_t> DisplayList::hitTest(math::Vec2 point, std::uint32_t window) const noexcept {
    for (std::size_t index = entries.size(); index > 0; --index) {
        const Entry& entry = entries[index - 1];
        if (entry.window != window || entry.ignoresPointer || entry.coverage == PointerCoverage::Pass || !entry.rect.contains(point) || !isInsideClip(entry, point)) {
            continue;
        }

        return index - 1;
    }

    return std::nullopt;
}

std::optional<std::size_t> DisplayList::hitTest(math::Vec2 point) const noexcept {
    if (entries.empty()) {
        return std::nullopt;
    }

    const std::uint32_t own = entries.front().window;
    for (std::size_t index = entries.size(); index > 0; --index) {
        const Entry& entry = entries[index - 1];
        if (entry.window == own || !entry.rect.contains(point)) {
            continue;
        }

        if (const std::optional<std::size_t> found = hitTest(point, entry.window)) {
            return found;
        }
    }

    return hitTest(point, own);
}

} // namespace haylen::ui
