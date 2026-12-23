#include "ui/components/collections/StaggeredPlacement.hpp"

#include <algorithm>
#include <cmath>

#include "ui/components/collections/GridLayout.hpp"
#include "ui/components/collections/SizeCache.hpp"

namespace haylen::ui {

StaggeredPlacement::StaggeredPlacement(SizeCache& cache) : sizes(cache) {}

void StaggeredPlacement::arrange(const CollectionLayout::Input& input) {
    take(input);
    placeFrom(0);
}

void StaggeredPlacement::arrangeFrom(const CollectionLayout::Input& input, std::size_t firstChanged) {
    const std::size_t previousLanes = lanes;
    take(input);
    placeFrom(lanes == previousLanes && !sizes.hasMovedEstimates() ? std::min(firstChanged, count) : 0);
}

// The spans of the input last only for the call, so the placement keeps which items take the whole line.
void StaggeredPlacement::take(const CollectionLayout::Input& input) {
    count = input.count;
    lanes = std::clamp<std::size_t>(input.lanes, 1, GridLayout::kMaxLanes);
    crossLength = input.crossLength;
    gap = input.gap;
    laneLength = std::max(0.0F, (crossLength - gap * static_cast<float>(lanes - 1)) / static_cast<float>(lanes));
    wholeLine.assign(count, false);
    for (std::size_t index = 0; index < input.spans.size() && index < count; ++index) {
        wholeLine[index] = input.spans[index] != 1;
    }

    itemLanes.resize(count);
    starts.resize(count);
    reach.resize(count);
    laneEnds.resize(lanes);
    moved = kSettled;
}

void StaggeredPlacement::measure(std::size_t index, float length) {
    const float before = sizes.getItemLength(index);
    sizes.measure(index, length);
    if (sizes.getItemLength(index) != before) {
        moved = std::min(moved, index);
    }
}

// Items or estimates that changed since the items were placed leave every item to the arrangement that follows, since they move items before the first length that moved.
void StaggeredPlacement::settle() {
    const std::size_t first = moved;
    moved = kSettled;
    if (first == kSettled || sizes.needsArrange()) {
        return;
    }

    placeFrom(first);
}

// Ties go to the lane nearest the start of the reading direction, so items fill a line from its start as a grid does.
void StaggeredPlacement::placeFrom(std::size_t first) {
    restoreLanes(first);
    double farthest = first > 0 ? reach[first - 1] : 0.0;
    for (std::size_t index = first; index < count; ++index) {
        const double length = sizes.getItemLength(index);
        double start = 0.0;
        if (wholeLine[index]) {
            start = *std::ranges::max_element(laneEnds);
            std::ranges::fill(laneEnds, start + length + gap);
            itemLanes[index] = kWholeLine;
        } else {
            const auto shortest = std::ranges::min_element(laneEnds);
            start = *shortest;
            *shortest = start + length + gap;
            itemLanes[index] = static_cast<std::uint16_t>(shortest - laneEnds.begin());
        }

        starts[index] = start;
        farthest = std::max(farthest, start + length);
        reach[index] = farthest;
    }

    sizes.markArranged();
}

// The lanes come back from the items before, walking back until every lane has its last item or an item that takes the whole line ends them all.
void StaggeredPlacement::restoreLanes(std::size_t index) {
    std::ranges::fill(laneEnds, -1.0);
    std::size_t open = lanes;
    for (std::size_t before = index; before > 0 && open > 0; --before) {
        const std::size_t item = before - 1;
        const double end = starts[item] + sizes.getItemLength(item) + gap;
        if (itemLanes[item] == kWholeLine) {
            for (double& lane : laneEnds) {
                lane = lane < 0.0 ? end : lane;
            }

            open = 0;
        } else if (laneEnds[itemLanes[item]] < 0.0) {
            laneEnds[itemLanes[item]] = end;
            --open;
        }
    }

    for (double& lane : laneEnds) {
        lane = std::max(lane, 0.0);
    }
}

double StaggeredPlacement::getOffset(std::size_t index) const {
    return starts[index];
}

float StaggeredPlacement::getExtent(std::size_t index) const {
    return sizes.getItemLength(index);
}

CollectionLayout::Slot StaggeredPlacement::getSlot(std::size_t index) const {
    if (itemLanes[index] == kWholeLine) {
        return {.crossStart = 0.0F, .crossLength = crossLength};
    }

    return {.crossStart = static_cast<float>(itemLanes[index]) * (laneLength + gap), .crossLength = laneLength};
}

double StaggeredPlacement::getTotal() const {
    return count == 0 ? 0.0 : reach[count - 1];
}

// The first item is the first whose farthest end passes the start, since every item before it ends before the start, and the last is the last that starts by the end, since every item after it starts after the end.
CollectionPlacement::Range StaggeredPlacement::findRange(double start, double end) const {
    const auto passing = std::ranges::upper_bound(reach, start);
    const std::size_t first = std::min(static_cast<std::size_t>(passing - reach.begin()), count - 1);
    const auto after = std::ranges::upper_bound(starts, end);
    const std::size_t starting = static_cast<std::size_t>(after - starts.begin());
    const std::size_t last = starting > 0 ? starting - 1 : 0;
    return {.first = first, .last = std::max(first, last)};
}

// The lanes seen so far are bits of a mask, since a placement holds at most 64 lanes, so widening a range allocates nothing.
CollectionPlacement::Range StaggeredPlacement::widen(const Range& range) const {
    static_assert(GridLayout::kMaxLanes <= 64, "The lanes of a staggered placement are bits of a mask of 64 bits.");
    const std::uint64_t every = lanes >= 64 ? ~std::uint64_t{0} : (std::uint64_t{1} << lanes) - 1;
    std::uint64_t seen = 0;
    std::size_t first = range.first;
    while (first > 0 && seen != every) {
        --first;
        const std::uint16_t lane = itemLanes[first];
        if (lane == kWholeLine) {
            break;
        }

        seen |= std::uint64_t{1} << lane;
    }

    seen = 0;
    std::size_t last = range.last;
    while (last + 1 < count && seen != every) {
        ++last;
        const std::uint16_t lane = itemLanes[last];
        if (lane == kWholeLine) {
            break;
        }

        seen |= std::uint64_t{1} << lane;
    }

    return {.first = first, .last = last};
}

std::size_t StaggeredPlacement::findFirstFrom(double offset, double settle) const {
    const auto found = std::ranges::lower_bound(starts, offset - settle);
    return std::min(static_cast<std::size_t>(found - starts.begin()), count - 1);
}

// The place at an offset is the last item that starts by it.
CollectionPlacement::Place StaggeredPlacement::findPlace(double offset) const {
    const auto after = std::ranges::upper_bound(starts, offset);
    const std::size_t index = after == starts.begin() ? 0 : static_cast<std::size_t>(after - starts.begin()) - 1;
    return {.start = starts[index], .length = sizes.getItemLength(index)};
}

std::optional<double> StaggeredPlacement::findNextStart(double offset) const {
    const double start = findPlace(offset).start;
    const auto next = std::ranges::upper_bound(starts, start);
    if (next == starts.end()) {
        return std::nullopt;
    }

    return *next;
}

// The item of the lane under the point whose place holds the offset, or past the end of a short lane its last item before the offset, among the items that reach the offset.
std::size_t StaggeredPlacement::findItemAt(double offset, float cross) const {
    const Range near = widen(findRange(offset, offset));
    const std::size_t lane = findLane(cross);
    std::size_t nearest = near.last;
    bool found = false;
    for (std::size_t index = near.first; index <= near.last; ++index) {
        const bool inLane = itemLanes[index] == kWholeLine || itemLanes[index] == lane;
        if (!inLane || starts[index] > offset) {
            continue;
        }

        if (offset < starts[index] + sizes.getItemLength(index) + gap) {
            return index;
        }

        nearest = index;
        found = true;
    }

    return found ? nearest : near.last;
}

std::size_t StaggeredPlacement::findLane(float cross) const noexcept {
    const float step = laneLength + gap;
    if (step <= 0.0F || cross <= 0.0F) {
        return 0;
    }

    return std::min(static_cast<std::size_t>(std::floor(cross / step)), lanes - 1);
}

} // namespace haylen::ui
