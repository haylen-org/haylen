#pragma once

#include <cstdint>

namespace haylen::ui {

// Counts what the paint of the UI did in a frame, so a node that records its paint in every frame shows in the statistics.
struct PaintStats {
    // The nodes that recorded their paint again, those that replayed the paint they kept, and those that recorded only the highlight of their box.
    std::uint32_t records = 0;
    std::uint32_t kept = 0;
    std::uint32_t highlights = 0;

    PaintStats& operator+=(const PaintStats& other) noexcept {
        records += other.records;
        kept += other.kept;
        highlights += other.highlights;
        return *this;
    }
};

} // namespace haylen::ui
