#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

#include "haylen/debug/ObjectCounter.hpp"
#include "haylen/debug/TrackedObject.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/VectorImage.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/Style.hpp"

namespace haylen::text {

class LayoutCache;
class Typesetter;

// A font whose glyph images live in texture pages: a TrueType font drawn through a signed distance field, or a bitmap font drawn from its own images. Sizes are pixel sizes, and every font shapes and lays text out the same way.
class Font {
  public:
    // One glyph at the native size of the font: the region of its image in a page, where the image goes from the pen on the baseline, and how far the pen moves after it. A color glyph has the vector image of its colors instead of a region of a page, and its source is the box of that image at the origin. The ink is the box that the outline of a TrueType glyph, or the paint of a color glyph, covers from the pen, which a line grows to hold where it reaches past the metrics of the font, and it stays empty for a bitmap font, whose line height holds its images.
    struct Glyph {
        math::Rect2D source{};
        math::Vec2 offset{};
        float advance = 0.0F;
        std::uint32_t page = 0;
        bool visible = false;
        graphics::VectorImage image{};
        math::Rect2D ink{};
    };

    // Where the image of a glyph lies as it draws: the texture of its page and its region there, or no texture for a glyph without an image. The texture lasts until the font adds another glyph.
    struct Place {
        const graphics::Texture* page = nullptr;
        math::Rect2D source{};
    };

    // A glyph of shaped text at the native size: its index in the font, the code point where its cluster starts, how far the pen moves after it, and where it sits from the pen with y pointing down.
    struct ShapedGlyph {
        std::uint32_t index = 0;
        std::size_t cluster = 0;
        float advance = 0.0F;
        math::Vec2 offset{};
    };

    // A run of text to shape in one script, language and direction. The text around the run gives the letters at its ends their joining forms, the script is an ISO 15924 tag such as `Arab` or `Deva`, a run without ligatures keeps a glyph for every letter, and a run without plugin shapers passes by those that apps and plugins add, whatever the typesetter of the font holds.
    struct Run {
        std::u32string_view text;
        std::size_t begin = 0;
        std::size_t end = 0;
        std::uint32_t script = 0;
        std::string_view language{};
        bool rightToLeft = false;
        bool ligatures = true;
        bool pluginShapers = true;
    };

    virtual ~Font();

    Font(const Font&) = delete;
    Font& operator=(const Font&) = delete;

    // Lays UTF-8 text out with this font alone, with the top-left of the block at the origin and the anchor left to the drawing. Layouts are cached by text and style, so text drawn every frame shapes once.
    [[nodiscard]] std::shared_ptr<const Layout> layout(std::string_view text, const Style& style);
    // Returns the size of the block that drawing the text covers, stretched by the scale of the style.
    [[nodiscard]] math::Vec2 measure(std::string_view text, const Style& style);

    // Tells whether the pages hold signed distance fields, which the text shader draws with outlines, weights and soft edges, rather than plain images.
    [[nodiscard]] virtual bool isDistanceField() const noexcept = 0;
    [[nodiscard]] virtual bool hasGlyph(char32_t codePoint) = 0;
    // Tells whether the glyph of a code point draws in its own colors, such as an emoji of a color font, rather than in the color of the text.
    [[nodiscard]] virtual bool hasColorGlyph(char32_t codePoint) = 0;

    // Shapes a run into glyphs in visual order, appended to the list. A TrueType font substitutes and places its glyphs through its OpenType tables, which join letters, form ligatures, place marks and kern, while a bitmap font sets one glyph per code point with its kerning pairs, mirrored and reversed in right-to-left runs.
    virtual void shape(const Run& run, std::vector<ShapedGlyph>& shaped) = 0;

    // Returns a glyph by the index shaping gave it. A TrueType font draws its missing glyph box for a code point it lacks, and a bitmap font draws nothing.
    [[nodiscard]] virtual const Glyph& getGlyph(std::uint32_t index) = 0;
    // The pages that the font made so far, and the texture of one of them, which throws `std::out_of_range` for a page that the font never made or let go of.
    [[nodiscard]] virtual std::size_t getPageCount() const noexcept = 0;
    [[nodiscard]] virtual const graphics::Texture& getPage(std::size_t index) const = 0;

    // Returns where a glyph of a layout lies now, for a draw. A TrueType font of many glyphs lets go of the pages that drew longest ago, and a glyph whose page went takes a new place here, so a layout stays right for as long as it is kept.
    [[nodiscard]] virtual Place place(const Layout::Glyph& glyph);

    // Makes the pages hold the glyphs added since the last call. The renderer calls it before drawing.
    virtual void sync() = 0;

    // Gives the glyphs of a layout their final images at once, for a draw into an image that lasts longer than its frame, such as a render target or a picture of the screen. A bitmap font has no other images.
    virtual void finish(const Layout& layout);

    // Returns the lines around the ink of a glyph at the native size, from the pen on the baseline with y pointing down, whose curves stray from the font by at most the tolerance in native pixels. The outer lines of every font run clockwise as the eye sees them and the holes the other way. A font without a distance field and a glyph that draws in its own colors have none. Throws like `getGlyph`.
    [[nodiscard]] virtual std::vector<std::vector<math::Vec2>> getOutlines(std::uint32_t index, float tolerance) = 0;

    // The size the glyph images were made for, the bake size of a TrueType font or the size of a bitmap font, which draws pixel for pixel at it.
    [[nodiscard]] float getNativeSize() const noexcept {
        return metrics.nativeSize;
    }
    [[nodiscard]] float getLineHeight(float size) const noexcept;
    [[nodiscard]] float getAscent(float size) const noexcept;
    // The height of the capital H above the baseline, or the ascent of a font without one, which centers a word of capitals on a line or a button.
    [[nodiscard]] float getCapHeight(float size) const noexcept;

    // The width of the counter of the letter o across its middle at a text size, which bounds how far a synthetic bold spreads the strokes of the font, or 0 for a font without one.
    [[nodiscard]] float getCounterWidth(float size) const noexcept;

    // Converts a length in pixels at a text size to the distance field units the text shader reads, where 0.5 spans the spread of the field. Fonts without a distance field convert everything to zero.
    [[nodiscard]] float toDistance(float pixels, float size) const noexcept;

    // The rules that the font lays text out with beyond those of the engine, which the fonts of the font library share.
    [[nodiscard]] const std::shared_ptr<Typesetter>& getTypesetter() const noexcept {
        return typesetter;
    }

    // Counts the changes of the font, such as a font file that hot reload read again, and of its typesetter, such as a shaper that a plugin added, so text laid out before a change lays out again.
    [[nodiscard]] std::uint64_t getRevision() const;

  protected:
    // Line metrics at the native size, with the height of the capital H above the baseline, or the ascent of a font without one. The spread is the reach of the distance field in native pixels, zero for a font without one, and the counter is the width of the counter of the letter o across its middle in native pixels, zero for a font without one.
    struct Metrics {
        float nativeSize = 0.0F;
        float ascent = 0.0F;
        float lineHeight = 0.0F;
        float capHeight = 0.0F;
        float spread = 0.0F;
        float counter = 0.0F;
    };

    // A font without a typesetter lays text out by the rules of the engine alone.
    Font(Metrics fontMetrics, std::shared_ptr<Typesetter> shared);

    // Takes the metrics of the font that changed, drops its layouts and counts a new revision.
    void change(Metrics value) noexcept;

  private:
    static debug::ObjectCounter& counter;

    Metrics metrics;
    std::shared_ptr<Typesetter> typesetter;
    std::unique_ptr<LayoutCache> layouts;
    std::uint64_t revision = 0;
    std::uint64_t rulesRevision = 0;
    debug::TrackedObject tracked{counter};
};

} // namespace haylen::text
