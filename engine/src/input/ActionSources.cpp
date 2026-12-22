#include "haylen/input/ActionSources.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace haylen::input {

std::uint64_t ActionSources::add(std::string action, std::vector<std::string> layouts, core::Lifetime owner) {
    if (action.empty()) {
        throw std::invalid_argument("A source of an action needs the name of the action.");
    }

    if (layouts.empty()) {
        throw std::invalid_argument("A source of an action needs the layouts of the devices that it stands in for.");
    }

    prune();
    const std::uint64_t id = next++;
    entries.push_back({.source = {.id = id, .action = std::move(action), .layouts = std::move(layouts)}, .owner = std::move(owner)});
    return id;
}

void ActionSources::update(std::uint64_t source, float value, math::Vec2 vector) noexcept {
    for (Entry& entry : entries) {
        if (entry.source.id == source) {
            entry.source.value = value;
            entry.source.vector = vector;
            return;
        }
    }
}

void ActionSources::remove(std::uint64_t source) noexcept {
    std::erase_if(entries, [source](const Entry& entry) { return entry.source.id == source; });
}

bool ActionSources::contains(std::uint64_t source) const noexcept {
    return std::ranges::any_of(entries, [source](const Entry& entry) { return entry.source.id == source && !entry.owner.isEnded(); });
}

const ActionSources::Source* ActionSources::find(std::string_view action) const noexcept {
    for (const Entry& entry : entries) {
        if (entry.source.action == action && !entry.owner.isEnded()) {
            return &entry.source;
        }
    }

    return nullptr;
}

bool ActionSources::standsIn(const Source& source, std::string_view layout) noexcept {
    return std::ranges::find(source.layouts, layout) != source.layouts.end();
}

void ActionSources::clear() noexcept {
    entries.clear();
}

void ActionSources::prune() noexcept {
    std::erase_if(entries, [](const Entry& entry) { return entry.owner.isEnded(); });
}

} // namespace haylen::input
