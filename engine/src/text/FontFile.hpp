#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include <hb.h>

#include "haylen/text/FontFormat.hpp"

namespace haylen::text {

// A font file read by HarfBuzz, which checks every table, offset and count of a TrueType or OpenType file before it uses them, so a font from any package is safe to read. A file of a font format with faces of its own reads through its `FontFace`, which gives HarfBuzz its characters, measures and outlines, and shapes without the tables of OpenType. Its font measures and draws in font units, the units of the em square of the file. The file never changes once read, so any thread measures and draws its glyphs.
class FontFile final {
  public:
    // The heights of a line in font units, with the descender below the baseline negative.
    struct LineMetrics {
        int ascender = 0;
        int descender = 0;
        int lineGap = 0;
    };

    // No coordinate of a font file reaches this many font units from the origin of its glyph, so a box that does comes from a broken file.
    static constexpr int kMaxReach = 1 << 16;

    // Reads the face of the bytes that stay where they are while the file and every font made from it live. The face picks a font of a collection, a `.ttc` file, by its index from 0, and a file of one font has only the face 0. Returns nothing for bytes without that face or whose face is not a font with glyphs, a character map and outlines or pictures whose ascender rises above its descender.
    [[nodiscard]] static std::optional<FontFile> read(std::span<const std::uint8_t> bytes, unsigned int face = 0);

    // Reads the face of bytes that the file takes along, which live while HarfBuzz holds any font made from them.
    [[nodiscard]] static std::optional<FontFile> read(std::vector<std::uint8_t> bytes, unsigned int face = 0);

    // Reads a file that a font format decoded, an OpenType font or a face of its own, which picked its face already.
    [[nodiscard]] static std::optional<FontFile> read(FontFormat::Decoded decoded, unsigned int face = 0);

    // Returns how many faces the bytes hold: the fonts of a collection, 1 for a font file and 0 for bytes that are neither.
    [[nodiscard]] static unsigned int countFaces(std::span<const std::uint8_t> bytes);

    [[nodiscard]] std::span<const std::uint8_t> getBytes() const noexcept {
        return bytes;
    }
    [[nodiscard]] hb_face_t& getFace() const noexcept {
        return *face;
    }
    [[nodiscard]] hb_font_t& getFont() const noexcept {
        return *font;
    }
    [[nodiscard]] unsigned int getUnitsPerEm() const noexcept {
        return unitsPerEm;
    }
    [[nodiscard]] unsigned int getGlyphCount() const noexcept {
        return glyphCount;
    }
    [[nodiscard]] const LineMetrics& getLineMetrics() const noexcept {
        return lineMetrics;
    }

    // Returns the glyph that the character map gives a code point, or 0, the glyph of missing characters, which a glyph past the glyphs of the file is too.
    [[nodiscard]] std::uint32_t findGlyph(char32_t codePoint) const noexcept;

    // Returns the glyph, or 0, the glyph of missing characters, when the file does not hold it, as a character map or a substitution of a broken file may name.
    [[nodiscard]] std::uint32_t getHeldGlyph(std::uint32_t glyph) const noexcept {
        return glyph < glyphCount ? glyph : 0;
    }

    [[nodiscard]] int getAdvance(std::uint32_t glyph) const noexcept;

    // Returns the box of the outline of a glyph in font units, or nothing for a glyph without one, such as a space, or with a box that reaches past `kMaxReach`.
    [[nodiscard]] std::optional<hb_glyph_extents_t> getExtents(std::uint32_t glyph) const noexcept;

    // Whether the glyph draws in its own colors: the `COLR` table of an OpenType font paints it, through a paint graph of version 1 or the layers of version 0, its `sbix` or `CBDT` table holds a PNG picture of it, or the face of its format says so.
    [[nodiscard]] bool isColored(std::uint32_t glyph) const;

    // Whether the `COLR` table paints the glyph.
    [[nodiscard]] bool hasLayers(std::uint32_t glyph) const;

    // The bytes of the largest PNG picture that the `sbix` or `CBDT` table holds of a glyph, or an empty blob without one, such as for a picture in another format.
    [[nodiscard]] std::unique_ptr<hb_blob_t, decltype(&hb_blob_destroy)> getPicture(std::uint32_t glyph) const;

    // The face of a format with faces of its own, which keeps the bytes that it reads, or null for an OpenType font.
    [[nodiscard]] const std::shared_ptr<const FontFace>& getDrawnFace() const noexcept {
        return drawnFace;
    }

    // Whether the engine draws the glyph: its colors, or its outline in a face whose real glyphs no bitmap table holds, as `GlyphTables::isDrawable` decides from the tables of an OpenType font. A face of a format draws all of its glyphs.
    [[nodiscard]] bool isDrawable(std::uint32_t glyph) const;

  private:
    using Blob = std::unique_ptr<hb_blob_t, decltype(&hb_blob_destroy)>;

    // A face of a format with the bytes that it reads, which go after it.
    struct Drawn {
        std::vector<std::uint8_t> bytes;
        std::shared_ptr<const FontFace> face;
    };

    // Turns the outline that a face draws into the calls of HarfBuzz.
    class OutlinePen;

    FontFile(Blob fileBlob, unsigned int index);
    explicit FontFile(const std::shared_ptr<const Drawn>& drawn);

    [[nodiscard]] static std::optional<FontFile> open(Blob fileBlob, unsigned int length, unsigned int index);
    static void release(void* owned);

    // The functions that read a face of a format for HarfBuzz, whose font data is the pointer that shares it.
    [[nodiscard]] static hb_font_funcs_t* getDrawnFuncs();
    [[nodiscard]] static hb_font_funcs_t* makeDrawnFuncs();
    [[nodiscard]] static const FontFace& getSharedFace(void* shared) noexcept;
    static void releaseFace(void* shared);
    static hb_blob_t* findNoTable(hb_face_t* tables, hb_tag_t tag, void* user);
    static hb_bool_t readLines(hb_font_t* source, void* shared, hb_font_extents_t* extents, void* user);
    static hb_bool_t readGlyph(hb_font_t* source, void* shared, hb_codepoint_t codePoint, hb_codepoint_t* glyph, void* user);
    static hb_position_t readAdvance(hb_font_t* source, void* shared, hb_codepoint_t glyph, void* user);
    static hb_bool_t readExtents(hb_font_t* source, void* shared, hb_codepoint_t glyph, hb_glyph_extents_t* extents, void* user);
    static hb_bool_t drawGlyph(hb_font_t* source, void* shared, hb_codepoint_t glyph, hb_draw_funcs_t* funcs, void* data, void* user);

    void freeze() noexcept;
    void measureLines();

    [[nodiscard]] bool hasTable(hb_tag_t tag) const;
    [[nodiscard]] bool isUsable() const;

    Blob blob;
    std::shared_ptr<const FontFace> drawnFace;
    std::unique_ptr<hb_face_t, decltype(&hb_face_destroy)> face;
    std::unique_ptr<hb_font_t, decltype(&hb_font_destroy)> font;
    std::span<const std::uint8_t> bytes;
    unsigned int unitsPerEm = 0;
    unsigned int glyphCount = 0;
    LineMetrics lineMetrics;

    // Whether a bitmap table holds pictures of the glyphs.
    bool pictured = false;
};

} // namespace haylen::text
