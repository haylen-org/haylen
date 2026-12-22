#include "3d/physics/jolt/ContactFilter.hpp"

#include <algorithm>
#include <utility>

namespace haylen::physics3d::jolt {

ContactFilter::Pair ContactFilter::keyOf(std::uint64_t first, std::uint64_t second) noexcept {
    return std::minmax(first, second);
}

void ContactFilter::addPair(std::uint64_t first, std::uint64_t second) {
    const Pair key = keyOf(first, second);
    pairs.insert(std::ranges::upper_bound(pairs, key), key);
}

void ContactFilter::removePair(std::uint64_t first, std::uint64_t second) {
    const auto found = std::ranges::lower_bound(pairs, keyOf(first, second));
    if (found != pairs.end() && *found == keyOf(first, second)) {
        pairs.erase(found);
    }
}

bool ContactFilter::isJoined(std::uint64_t first, std::uint64_t second) const {
    return std::ranges::binary_search(pairs, keyOf(first, second));
}

} // namespace haylen::physics3d::jolt
