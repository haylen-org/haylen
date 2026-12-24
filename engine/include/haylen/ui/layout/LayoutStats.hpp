#pragma once

#include <cstdint>

namespace haylen::ui {

// Counts what the layout of the UI did in a frame, so a node that measures again and again, or a change that lays out more than it should, shows in the statistics.
struct LayoutStats {
    // Why a subtree laid out again: its GUI got another area or display, what every node reads changed, such as the theme, the fonts, the text scale or the language, or a node in it changed.
    struct Roots {
        std::uint32_t area = 0;
        std::uint32_t environment = 0;
        std::uint32_t change = 0;
    };

    // The measures that worked out the content of a node, and those that the cache of the node answered.
    std::uint32_t measures = 0;
    std::uint32_t cacheHits = 0;

    // The arranges that placed the content of a node, which skip a node that keeps its place and holds nothing that changed.
    std::uint32_t arranges = 0;
    Roots roots;

    LayoutStats& operator+=(const LayoutStats& other) noexcept {
        measures += other.measures;
        cacheHits += other.cacheHits;
        arranges += other.arranges;
        roots.area += other.roots.area;
        roots.environment += other.roots.environment;
        roots.change += other.roots.change;
        return *this;
    }
};

} // namespace haylen::ui
