#pragma once

#include <cstdint>

namespace haylen::ui {

// Counts what the styles of the UI did in a frame, so a node whose states change again and again, or a theme that resolves more than it should, shows in the statistics.
struct StyleStats {
    // The nodes whose style changed with their states or conditions, those that worked their style out from its layers, and those that their cache answered.
    std::uint32_t changes = 0;
    std::uint32_t resolves = 0;
    std::uint32_t cacheHits = 0;

    StyleStats& operator+=(const StyleStats& other) noexcept {
        changes += other.changes;
        resolves += other.resolves;
        cacheHits += other.cacheHits;
        return *this;
    }
};

} // namespace haylen::ui
