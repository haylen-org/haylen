#include "haylen/ui/paint/Panes.hpp"

#include <algorithm>
#include <ranges>
#include <tuple>
#include <utility>

namespace haylen::ui {

void Panes::recover() noexcept {
    open.clear();
    clips.clear();
}

void Panes::beginFrame(const math::Rect2D& area) {
    display = area;
    clips.clear();
    std::swap(shown, drawing);
    drawing.clear();
    for (std::size_t index = 0; index < used; ++index) {
        panes[index].commands.clear();
        panes[index].last = 0;
    }

    used = 0;
}

void Panes::begin(const Options& options) {
    const std::span<Pane> begun(panes.data(), used);
    const auto found = std::ranges::find(begun, options.id, &Pane::id);
    clips.push_back(options.clip.value_or(options.area));
    if (found != begun.end()) {
        found->drawn = false;
        open.push_back(static_cast<std::size_t>(std::distance(begun.begin(), found)));
        return;
    }

    if (used == panes.size()) {
        panes.emplace_back();
    }

    // A pane inside another takes the group of the pane around it, and it takes no input while that pane is inert.
    const Pane* outer = open.empty() ? nullptr : &panes[open.back()];
    Pane& pane = panes[used];
    pane.id = options.id;
    pane.area = options.area;
    pane.inert = options.inert || (outer != nullptr && outer->inert);
    pane.input = options.input && !pane.inert;
    pane.stack = options.stack;
    pane.rank = options.rank;
    pane.group = outer != nullptr ? outer->group : options.group;
    pane.order = used;
    pane.base = options.id;
    pane.raised = 0;
    pane.drawn = false;

    // The pane takes the place of the one it draws over, unless that one did not begin in this frame or draws with another group.
    const Pane* base = options.over ? find(*options.over) : nullptr;
    if (base != nullptr && base->group == pane.group) {
        pane.inert = pane.inert || base->inert;
        pane.input = pane.input && !pane.inert;
        pane.stack = base->stack;
        pane.rank = base->rank;
        pane.order = base->order;
        pane.base = base->base;
        pane.raised = used;
    }

    open.push_back(used);
    ++used;
}

void Panes::end() {
    open.pop_back();
    clips.pop_back();
}

void Panes::pushClip(const math::Rect2D& area) {
    clips.push_back(area.intersection(getClip()));
}

void Panes::popClip() {
    clips.pop_back();
}

std::optional<Panes::Id> Panes::getCurrent() const noexcept {
    if (open.empty()) {
        return std::nullopt;
    }

    return panes[open.back()].id;
}

void Panes::record(const Command& command) {
    panes[open.back()].commands.push_back(command);
}

const Panes::Pane* Panes::find(Id id) const noexcept {
    const std::span<const Pane> begun(panes.data(), used);
    const auto found = std::ranges::find(begun, id, &Pane::id);
    return found != begun.end() ? &*found : nullptr;
}

void Panes::takeGroup(const void* group, std::vector<const Pane*>& taken) {
    taken.clear();
    for (std::size_t index = 0; index < used; ++index) {
        Pane& pane = panes[index];
        if (pane.group == group && !pane.drawn) {
            pane.drawn = true;
            pane.first = std::exchange(pane.last, pane.commands.size());
            taken.push_back(&pane);
        }
    }

    // The order of each pane is its own, so this sort keeps the order they began in without the buffer that a stable sort allocates.
    // clang-format off
    std::ranges::sort(taken, [](const Pane* lhs, const Pane* rhs) {
        return std::tie(lhs->stack, lhs->rank, lhs->order, lhs->raised) < std::tie(rhs->stack, rhs->rank, rhs->order, rhs->raised);
    });
    // clang-format on

    // A pane that draws again keeps its place under the pointer, below the panes that opened over it.
    for (const Pane* pane : taken) {
        if (std::ranges::find(drawing, pane->id, &Shown::id) == drawing.end()) {
            drawing.push_back({.id = pane->id, .base = pane->base, .area = pane->area, .input = pane->input});
        }
    }
}

std::optional<Panes::Id> Panes::findAt(math::Vec2 point, bool frameActive) const noexcept {
    const std::vector<Shown>& stacked = frameActive ? shown : drawing;
    for (const Shown& pane : std::views::reverse(stacked)) {
        if (pane.input && pane.area.contains(point)) {
            return pane.id;
        }
    }

    return std::nullopt;
}

Panes::Id Panes::findBase(Id id, bool frameActive) const noexcept {
    const std::vector<Shown>& stacked = frameActive ? shown : drawing;
    const auto found = std::ranges::find(stacked, id, &Shown::id);
    return found != stacked.end() ? found->base : id;
}

} // namespace haylen::ui
