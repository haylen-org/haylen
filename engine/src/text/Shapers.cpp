#include "haylen/text/Shapers.hpp"

#include <stdexcept>
#include <string>
#include <utility>

namespace haylen::text {

core::Connection Shapers::add(std::shared_ptr<Shaper> shaper, core::Lifetime owner) {
    if (!shaper) {
        throw std::invalid_argument("Text needs a shaper to add.");
    }

    return shapers.add(std::move(shaper), std::move(owner));
}

// The glyphs that a shaper wrote before it left the run never reach the next one.
bool Shapers::shape(const Shaper::Source& font, const Font::Run& run, std::vector<Shaper::Glyph>& glyphs) const {
    // clang-format off
    const std::shared_ptr<Shaper> taken = shapers.findLast([&](Shaper& shaper) {
        glyphs.clear();
        return shaper.shape(font, run, glyphs);
    });
    // clang-format on
    if (!taken) {
        return false;
    }

    for (const Shaper::Glyph& glyph : glyphs) {
        if (glyph.cluster < run.begin || glyph.cluster >= run.end) {
            throw std::runtime_error("A shaper of a plugin gave a glyph to the character " + std::to_string(glyph.cluster) + " of a text whose shaped part goes from the character " + std::to_string(run.begin) + " to before " + std::to_string(run.end) + ". Report it to the author of the shaper.");
        }
    }

    return true;
}

void Shapers::releaseFont(std::uint64_t font) const {
    shapers.forEach([font](Shaper& shaper) { shaper.releaseFont(font); });
}

} // namespace haylen::text
