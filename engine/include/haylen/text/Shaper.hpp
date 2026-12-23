#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/math/Vec2.hpp"
#include "haylen/text/Font.hpp"

namespace haylen::text {

// Turns the letters of runs of text into the glyphs of a font in place of the shaper of the engine, which `Shapers` holds, such as a shaper of a script with rules of its own or one that uses the text system of the platform. It runs on the frame thread.
class Shaper {
  public:
    // The font that draws a run: its id, which no other font of the app takes, and its file, the OpenType font that the engine reads or the file of a font of a format with faces of its own, which stays where it is until `releaseFont`, with the index of the face in it, its em square and its glyphs.
    struct Source {
        std::uint64_t id = 0;
        std::span<const std::uint8_t> file;
        unsigned int face = 0;
        unsigned int unitsPerEm = 0;
        unsigned int glyphCount = 0;
    };

    // A glyph of the run in font units, with y pointing up: its index in the font, the index of the first code point that it draws, inside the run, how far the pen moves after it and where it sits from the pen.
    struct Glyph {
        std::uint32_t index = 0;
        std::size_t cluster = 0;
        float advance = 0.0F;
        math::Vec2 offset{};
    };

    Shaper() = default;
    virtual ~Shaper() = default;

    Shaper(const Shaper&) = delete;
    Shaper& operator=(const Shaper&) = delete;

    // Shapes a run into the empty list, from left to right as its glyphs show, or returns false to leave it to the shaper added before, and in the end to the engine.
    [[nodiscard]] virtual bool shape(const Source& font, const Font::Run& run, std::vector<Glyph>& glyphs) = 0;

    // Tells that a font ended or read another file, so the shaper lets go of what it kept under its id.
    virtual void releaseFont(std::uint64_t) noexcept {}
};

} // namespace haylen::text
