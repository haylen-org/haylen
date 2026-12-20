#include "platform/linux/LinuxToldElements.hpp"

#include <algorithm>
#include <iterator>
#include <unordered_set>
#include <utility>

namespace haylen::platform {

// The elements that left go before the changed ones, since an element that an update removes and gives again comes back new. An element that joins a parent, new or moved, joins it once the update is in place.
const LinuxToldElements::Report& LinuxToldElements::apply(const AccessibilityElements& elements, const AccessibilityElements::Changes& changes) {
    report.properties.clear();
    report.children.clear();
    departures.clear();
    arrivals.clear();
    takeDepartures(changes);

    for (const std::uint64_t id : changes.changed) {
        AccessibilityElements::Entry entry = elements.find(id).value();
        const auto known = entries.find(id);
        if (known == entries.end()) {
            entries.emplace(id, std::move(entry));
            arrivals.push_back(id);
            continue;
        }

        AccessibilityElements::Entry& previous = known->second;
        if (previous.element.parent != entry.element.parent || previous.order != entry.order) {
            departures.push_back({.id = id, .parent = previous.element.parent});
            arrivals.push_back(id);
        }

        report.properties.push_back({.before = std::move(previous.element), .after = entry.element});
        previous = std::move(entry);
    }

    tellDepartures();
    tellArrivals(elements);
    return report;
}

bool LinuxToldElements::contains(std::uint64_t id) const {
    return entries.contains(id);
}

// The elements that the update removed, or every element that a tree that replaces the last one leaves out, which the assistive technologies stop hearing of with their children.
void LinuxToldElements::takeDepartures(const AccessibilityElements::Changes& changes) {
    if (changes.replaces) {
        const std::unordered_set<std::uint64_t> kept(changes.changed.begin(), changes.changed.end());
        for (const auto& [id, entry] : entries) {
            if (!kept.contains(id)) {
                departures.push_back({.id = id, .parent = entry.element.parent});
            }
        }
    } else {
        for (const std::uint64_t id : changes.removed) {
            const auto found = entries.find(id);
            if (found != entries.end()) {
                departures.push_back({.id = id, .parent = found->second.element.parent});
            }
        }
    }

    for (const Departure& departure : departures) {
        entries.erase(departure.id);
        childLists.erase(departure.id);
    }
}

// A child is told at the place it had among the children that the assistive technologies know at that moment, which loses it once it is told. A child whose parent left, or left and came back new, is in no list and tells nothing.
void LinuxToldElements::tellDepartures() {
    for (const Departure& departure : departures) {
        const auto list = childLists.find(departure.parent);
        if (list == childLists.end()) {
            continue;
        }

        std::vector<std::uint64_t>& siblings = list->second;
        const auto place = std::ranges::find(siblings, departure.id);
        if (place == siblings.end()) {
            continue;
        }

        report.children.push_back({.parent = departure.parent, .child = departure.id, .index = static_cast<std::size_t>(std::distance(siblings.begin(), place)), .added = false});
        siblings.erase(place);
    }
}

// The children that stayed keep the order they had among themselves, so each arrival told in the order of the places of the update lands at its place, and the parent then has the children that the update gives it.
void LinuxToldElements::tellArrivals(const AccessibilityElements& elements) {
    if (arrivals.empty()) {
        return;
    }

    std::vector<std::uint64_t> parents;
    for (const std::uint64_t id : arrivals) {
        parents.push_back(entries.at(id).element.parent);
    }

    std::ranges::sort(parents);
    const auto repeated = std::ranges::unique(parents);
    parents.erase(repeated.begin(), repeated.end());
    const std::unordered_set<std::uint64_t> arrived(arrivals.begin(), arrivals.end());
    for (const std::uint64_t parent : parents) {
        std::vector<std::uint64_t> current = elements.getChildren(parent);
        for (std::size_t index = 0; index < current.size(); ++index) {
            if (arrived.contains(current[index])) {
                report.children.push_back({.parent = parent, .child = current[index], .index = index, .added = true});
            }
        }

        childLists.insert_or_assign(parent, std::move(current));
    }
}

} // namespace haylen::platform
