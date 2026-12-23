#pragma once

#include <cstdint>
#include <span>

#include "haylen/math/Vec2.hpp"

namespace haylen::text {

// One face of a font file whose format holds its glyphs in a way of its own, such as drawn emoji, which a `FontFormat` opens and a font draws like the glyphs of an OpenType font. Every length is in font units, with y pointing up from the baseline, and the glyph 0 is the glyph of missing characters. Any thread calls a face, so what it holds never changes.
class FontFace {
  public:
    // The height of the em square, how many glyphs the face holds and the heights of a line, with the descender below the baseline negative.
    struct Metrics {
        int unitsPerEm = 0;
        unsigned int glyphCount = 0;
        int ascender = 0;
        int descender = 0;
        int lineGap = 0;
    };

    // How far the pen moves after a glyph, the box of what it draws, which is empty for a space, and whether it draws in its own colors through `paint` instead of its outline.
    struct Glyph {
        int advance = 0;
        int left = 0;
        int bottom = 0;
        int right = 0;
        int top = 0;
        bool colored = false;
    };

    // Receives the outline of a glyph. A move starts a contour, which closes with a line back to its start.
    class Pen {
      public:
        virtual ~Pen() = default;

        virtual void moveTo(math::Vec2 to) = 0;
        virtual void lineTo(math::Vec2 to) = 0;
        virtual void quadraticTo(math::Vec2 control, math::Vec2 to) = 0;
        virtual void cubicTo(math::Vec2 first, math::Vec2 second, math::Vec2 to) = 0;
    };

    FontFace() = default;
    virtual ~FontFace() = default;

    FontFace(const FontFace&) = delete;
    FontFace& operator=(const FontFace&) = delete;

    [[nodiscard]] virtual Metrics getMetrics() const = 0;

    // Returns the glyph of a code point, or 0 for a code point that the face lacks.
    [[nodiscard]] virtual std::uint32_t findGlyph(char32_t codePoint) const = 0;
    [[nodiscard]] virtual Glyph measure(std::uint32_t glyph) const = 0;
    virtual void drawOutline(std::uint32_t glyph, Pen& pen) const = 0;

    // Paints a colored glyph so its box fills an image of the size, in RGBA8 pixels with straight alpha from the top row, which start transparent. A font asks for each size that the glyph draws at.
    virtual void paint(std::uint32_t glyph, int width, int height, std::span<std::uint8_t> pixels) const = 0;
};

} // namespace haylen::text
