#pragma once

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

#include "haylen/platform/AccessibilityElement.hpp"
#include "platform/AccessibilityElements.hpp"

namespace haylen::platform::linux {

// The elements of the app as the assistive technologies of Linux last heard of them, with the children of each parent in the order they heard of them, so each update tells its changes against what they know. A child that leaves or joins its parent is told at the place that the assistive technologies count it at when they hear of it, as the children events of AT-SPI need.
class ToldElements final {
  public:
    // An element that the update gave again, as the assistive technologies last heard of it and as the update gives it.
    struct PropertyChange {
        AccessibilityElement before;
        AccessibilityElement after;
    };

    // A child that left or joined the children of a parent, where the parent 0 is the window, at its place among them when the event is told.
    struct ChildChange {
        std::uint64_t parent = 0;
        std::uint64_t child = 0;
        std::size_t index = 0;
        bool added = false;
    };

    // What an update tells, which lasts until the next update: the elements given again, then the children that left and the children that joined, in the order to tell them.
    struct Report {
        std::vector<PropertyChange> properties;
        std::vector<ChildChange> children;
    };

    // Takes the changes of an update of the elements. A parent that left with its children tells nothing of them, and the children that joined are told in the order of their places, so each place counts the children told before it.
    const Report& apply(const AccessibilityElements& elements, const AccessibilityElements::Changes& changes);

    [[nodiscard]] bool contains(std::uint64_t id) const;

  private:
    // An element that left the children of its parent, which the update removed or moved.
    struct Departure {
        std::uint64_t id = 0;
        std::uint64_t parent = 0;
    };

    void takeDepartures(const AccessibilityElements::Changes& changes);
    void tellDepartures();
    void tellArrivals(const AccessibilityElements& elements);

    std::unordered_map<std::uint64_t, AccessibilityElements::Entry> entries;
    // The children of each parent, where the parent 0 is the window, in the order that the assistive technologies heard of them.
    std::unordered_map<std::uint64_t, std::vector<std::uint64_t>> childLists;
    std::vector<Departure> departures;
    std::vector<std::uint64_t> arrivals;
    Report report;
};

} // namespace haylen::platform::linux
