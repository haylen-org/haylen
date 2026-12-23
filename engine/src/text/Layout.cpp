#include "haylen/text/Layout.hpp"

#include <algorithm>
#include <functional>
#include <iterator>

#include "haylen/text/Font.hpp"

namespace haylen::text {

void Layout::syncFonts(bool kept) const {
    for (const Look& look : looks) {
        look.font->sync();
        if (kept) {
            look.font->finish(*this);
        }
    }
}

math::Rect2D Layout::getLineBox(const Glyph& glyph) const noexcept {
    const auto line = std::ranges::upper_bound(lines, glyph.character, {}, &Line::endCharacter);
    return line != lines.end() ? line->box : math::Rect2D{0.0F, 0.0F, size.x, size.y};
}

// The run of a character is the last one that starts at or before it.
math::Color Layout::getColor(const Glyph& glyph, std::span<const ColorRun> runs, math::Color fallback) const noexcept {
    if (runs.empty() || glyph.character >= characters.size()) {
        return fallback;
    }

    const std::size_t position = characters[glyph.character].begin;
    const auto after = std::ranges::upper_bound(runs, position, std::less{}, &ColorRun::begin);
    if (after == runs.begin()) {
        return fallback;
    }

    const ColorRun& run = *std::prev(after);
    return position < run.end ? run.color : fallback;
}

} // namespace haylen::text
