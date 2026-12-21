#include "haylen/ui/OverlayCollector.hpp"

#include <algorithm>
#include <utility>

namespace haylen::ui {

void OverlayCollector::open(TargetId key, TargetId returnFocus) {
    if (isOpen(key)) {
        return;
    }

    entries.push_back({.key = key, .returnFocus = returnFocus});
}

bool OverlayCollector::close(TargetId key) {
    const auto found = std::ranges::find(entries, key, &Entry::key);
    if (found == entries.end()) {
        return false;
    }

    closeFrom(static_cast<std::size_t>(found - entries.begin()));
    return true;
}

bool OverlayCollector::closeTop() {
    if (entries.empty()) {
        return false;
    }

    closeFrom(entries.size() - 1);
    return true;
}

void OverlayCollector::clear() noexcept {
    entries.clear();
    returning.reset();
}

// The focus goes back to where it was before the lowest overlay that closes opened.
void OverlayCollector::closeFrom(std::size_t index) {
    returning = entries[index].returnFocus;
    entries.erase(entries.begin() + static_cast<std::ptrdiff_t>(index), entries.end());
}

bool OverlayCollector::isOpen(TargetId key) const noexcept {
    return std::ranges::find(entries, key, &Entry::key) != entries.end();
}

std::optional<TargetId> OverlayCollector::getTop() const noexcept {
    if (entries.empty()) {
        return std::nullopt;
    }

    return entries.back().key;
}

void OverlayCollector::cover(TargetId key, const math::Rect2D& frame, std::optional<Panes::Id> pane) {
    const auto found = std::ranges::find(entries, key, &Entry::key);
    if (found == entries.end()) {
        return;
    }

    found->frame = frame;
    found->pane = pane;
    found->drawn = true;
}

void OverlayCollector::endFrame() {
    const auto hidden = std::ranges::find(entries, false, &Entry::drawn);
    if (hidden != entries.end()) {
        closeFrom(static_cast<std::size_t>(hidden - entries.begin()));
    }

    for (Entry& entry : entries) {
        entry.drawn = false;
    }
}

bool OverlayCollector::isOverlayPane(Panes::Id pane) const noexcept {
    return std::ranges::any_of(entries, [pane](const Entry& entry) { return entry.pane == pane; });
}

bool OverlayCollector::contains(math::Vec2 point) const noexcept {
    return std::ranges::any_of(entries, [point](const Entry& entry) { return entry.frame.contains(point); });
}

bool OverlayCollector::dismissAt(math::Vec2 point) {
    if (entries.empty()) {
        return false;
    }

    std::size_t kept = entries.size();
    while (kept > 0 && !entries[kept - 1].frame.contains(point)) {
        --kept;
    }

    if (kept < entries.size()) {
        closeFrom(kept);
    }

    return kept == 0;
}

std::optional<TargetId> OverlayCollector::takeReturnFocus() noexcept {
    return std::exchange(returning, std::nullopt);
}

} // namespace haylen::ui
