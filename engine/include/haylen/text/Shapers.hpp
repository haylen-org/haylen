#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/OwnedList.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/Shaper.hpp"

namespace haylen::text {

// The shapers that apps and plugins add to the text of the engine, which plugins of any language reach as the registry `haylen.text.Shapers` of the contract. Each run of a TrueType font asks them from the one added last, and a run that none of them shapes goes to the shaper of the engine, HarfBuzz. They run on the frame thread.
class Shapers final {
  public:
    Shapers() = default;

    Shapers(const Shapers&) = delete;
    Shapers& operator=(const Shapers&) = delete;

    // Adds a shaper until its owner ends or the connection is disconnected, and text that is laid out already is laid out again. Throws `std::invalid_argument` for no shaper.
    core::Connection add(std::shared_ptr<Shaper> shaper, core::Lifetime owner);

    // Shapes a run through the shapers and returns whether one of them took it. Throws `std::runtime_error` for a glyph that belongs to no letter of the run.
    [[nodiscard]] bool shape(const Shaper::Source& font, const Font::Run& run, std::vector<Shaper::Glyph>& glyphs) const;

    // Returns the id of a font that starts, which it hands to every shaper that it asks and gives back to `releaseFont` once.
    [[nodiscard]] std::uint64_t addFont() noexcept {
        return ++lastFont;
    }
    void releaseFont(std::uint64_t font) const;

    // Grows whenever a shaper starts or stops answering.
    [[nodiscard]] std::uint64_t getRevision() const {
        return shapers.getRevision();
    }

  private:
    core::OwnedList<Shaper> shapers;
    std::uint64_t lastFont = 0;
};

} // namespace haylen::text
