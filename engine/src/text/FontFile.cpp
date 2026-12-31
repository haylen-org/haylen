#include "text/FontFile.hpp"

#include <algorithm>
#include <cstdlib>
#include <new>
#include <utility>
#include <vector>

#include <hb-ot.h>

#include "haylen/platform/BoundaryGuard.hpp"
#include "text/GlyphTables.hpp"

namespace haylen::text {

class FontFile::OutlinePen final : public FontFace::Pen {
  public:
    OutlinePen(hb_draw_funcs_t* drawFuncs, void* drawData) noexcept : funcs(drawFuncs), data(drawData) {}

    void moveTo(math::Vec2 to) override {
        hb_draw_move_to(funcs, data, &state, to.x, to.y);
    }
    void lineTo(math::Vec2 to) override {
        hb_draw_line_to(funcs, data, &state, to.x, to.y);
    }
    void quadraticTo(math::Vec2 control, math::Vec2 to) override {
        hb_draw_quadratic_to(funcs, data, &state, control.x, control.y, to.x, to.y);
    }
    void cubicTo(math::Vec2 first, math::Vec2 second, math::Vec2 to) override {
        hb_draw_cubic_to(funcs, data, &state, first.x, first.y, second.x, second.y, to.x, to.y);
    }

    // Closes the last contour once the face drew the glyph.
    void finish() {
        hb_draw_close_path(funcs, data, &state);
    }

  private:
    hb_draw_funcs_t* funcs;
    void* data;
    hb_draw_state_t state = HB_DRAW_STATE_DEFAULT;
};

std::optional<FontFile> FontFile::read(std::span<const std::uint8_t> bytes, unsigned int face) {
    if (!std::in_range<unsigned int>(bytes.size())) {
        return std::nullopt;
    }

    const auto* const contents = reinterpret_cast<const char*>(bytes.data());
    const auto length = static_cast<unsigned int>(bytes.size());
    return open(Blob(hb_blob_create(contents, length, HB_MEMORY_MODE_READONLY, nullptr, nullptr), &hb_blob_destroy), length, face);
}

std::optional<FontFile> FontFile::read(std::vector<std::uint8_t> bytes, unsigned int face) {
    if (!std::in_range<unsigned int>(bytes.size())) {
        return std::nullopt;
    }

    auto owned = std::make_unique<std::vector<std::uint8_t>>(std::move(bytes));
    const auto* const contents = reinterpret_cast<const char*>(owned->data());
    const auto length = static_cast<unsigned int>(owned->size());
    return open(Blob(hb_blob_create(contents, length, HB_MEMORY_MODE_READONLY, owned.release(), &FontFile::release), &hb_blob_destroy), length, face);
}

std::optional<FontFile> FontFile::read(FontFormat::Decoded decoded, unsigned int face) {
    if (!decoded.face) {
        return read(std::move(decoded.bytes), face);
    }

    auto drawn = std::make_shared<Drawn>();
    drawn->bytes = std::move(decoded.bytes);
    drawn->face = std::move(decoded.face);
    const FontFace::Metrics metrics = drawn->face->getMetrics();
    if (metrics.unitsPerEm < 1 || metrics.glyphCount == 0 || metrics.ascender <= metrics.descender) {
        return std::nullopt;
    }

    return FontFile(drawn);
}

unsigned int FontFile::countFaces(std::span<const std::uint8_t> bytes) {
    if (!std::in_range<unsigned int>(bytes.size())) {
        return 0;
    }

    const auto* const contents = reinterpret_cast<const char*>(bytes.data());
    const auto length = static_cast<unsigned int>(bytes.size());
    const Blob blob(hb_blob_create(contents, length, HB_MEMORY_MODE_READONLY, nullptr, nullptr), &hb_blob_destroy);
    if (hb_blob_get_length(blob.get()) != length) {
        throw std::bad_alloc();
    }

    return hb_face_count(blob.get());
}

void FontFile::release(void* owned) {
    platform::BoundaryGuard::run(__func__, [&] { const std::unique_ptr<std::vector<std::uint8_t>> released(static_cast<std::vector<std::uint8_t>*>(owned)); });
}

// HarfBuzz hands out an empty blob when it cannot allocate one, which would read as a file without a font, and the empty face for an index past the faces of the blob.
std::optional<FontFile> FontFile::open(Blob fileBlob, unsigned int length, unsigned int index) {
    if (hb_blob_get_length(fileBlob.get()) != length) {
        throw std::bad_alloc();
    }

    if (index >= hb_face_count(fileBlob.get())) {
        return std::nullopt;
    }

    FontFile file(std::move(fileBlob), index);
    if (!file.isUsable()) {
        return std::nullopt;
    }

    return file;
}

// HarfBuzz positions in font units once the scale of the font is its em square.
FontFile::FontFile(Blob fileBlob, unsigned int index) : blob(std::move(fileBlob)), face(hb_face_create(blob.get(), index), &hb_face_destroy), font(nullptr, &hb_font_destroy) {
    unsigned int length = 0;
    const char* contents = hb_blob_get_data(blob.get(), &length);
    bytes = {reinterpret_cast<const std::uint8_t*>(contents), length};
    unitsPerEm = hb_face_get_upem(face.get());
    glyphCount = hb_face_get_glyph_count(face.get());

    pictured = hb_ot_color_has_png(face.get()) != 0;

    font.reset(hb_font_create(face.get()));
    hb_font_set_scale(font.get(), static_cast<int>(unitsPerEm), static_cast<int>(unitsPerEm));
    freeze();
    measureLines();
}

// The shared pointer of the face keeps the bytes that it reads, and HarfBuzz keeps one of its own as the data of the font, so an image of a glyph lives after the font.
FontFile::FontFile(const std::shared_ptr<const Drawn>& drawn) : blob(nullptr, &hb_blob_destroy), drawnFace(drawn, drawn->face.get()), face(hb_face_create_for_tables(&FontFile::findNoTable, nullptr, nullptr), &hb_face_destroy), font(nullptr, &hb_font_destroy), bytes(drawn->bytes) {
    const FontFace::Metrics metrics = drawnFace->getMetrics();
    unitsPerEm = static_cast<unsigned int>(metrics.unitsPerEm);
    glyphCount = metrics.glyphCount;
    hb_face_set_upem(face.get(), unitsPerEm);
    hb_face_set_glyph_count(face.get(), glyphCount);

    font.reset(hb_font_create(face.get()));
    auto shared = std::make_unique<std::shared_ptr<const FontFace>>(drawnFace);
    hb_font_set_funcs(font.get(), getDrawnFuncs(), shared.release(), &FontFile::releaseFace);
    hb_font_set_scale(font.get(), metrics.unitsPerEm, metrics.unitsPerEm);
    freeze();
    measureLines();
}

// HarfBuzz lets every thread read a face and a font that no longer change.
void FontFile::freeze() noexcept {
    hb_face_make_immutable(face.get());
    hb_font_make_immutable(font.get());
}

void FontFile::measureLines() {
    hb_font_extents_t extents{};
    hb_font_get_h_extents(font.get(), &extents);
    lineMetrics = {.ascender = extents.ascender, .descender = extents.descender, .lineGap = extents.line_gap};
}

hb_font_funcs_t* FontFile::getDrawnFuncs() {
    static hb_font_funcs_t* const funcs = makeDrawnFuncs();
    return funcs;
}

// Every font of a face of a format shares one immutable table of functions, which lives as long as the process.
hb_font_funcs_t* FontFile::makeDrawnFuncs() {
    hb_font_funcs_t* funcs = hb_font_funcs_create();
    hb_font_funcs_set_font_h_extents_func(funcs, &FontFile::readLines, nullptr, nullptr);
    hb_font_funcs_set_nominal_glyph_func(funcs, &FontFile::readGlyph, nullptr, nullptr);
    hb_font_funcs_set_glyph_h_advance_func(funcs, &FontFile::readAdvance, nullptr, nullptr);
    hb_font_funcs_set_glyph_extents_func(funcs, &FontFile::readExtents, nullptr, nullptr);
    hb_font_funcs_set_draw_glyph_or_fail_func(funcs, &FontFile::drawGlyph, nullptr, nullptr);
    hb_font_funcs_make_immutable(funcs);
    return funcs;
}

const FontFace& FontFile::getSharedFace(void* shared) noexcept {
    return **static_cast<const std::shared_ptr<const FontFace>*>(shared);
}

void FontFile::releaseFace(void* shared) {
    platform::BoundaryGuard::run(__func__, [&] { const std::unique_ptr<std::shared_ptr<const FontFace>> face(static_cast<std::shared_ptr<const FontFace>*>(shared)); });
}

hb_blob_t* FontFile::findNoTable(hb_face_t*, hb_tag_t, void*) {
    return platform::BoundaryGuard::run(__func__, nullptr, [] { return hb_blob_get_empty(); });
}

hb_bool_t FontFile::readLines(hb_font_t*, void* shared, hb_font_extents_t* extents, void*) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, 0, [&]() -> hb_bool_t {
        const FontFace::Metrics metrics = getSharedFace(shared).getMetrics();
        extents->ascender = metrics.ascender;
        extents->descender = metrics.descender;
        extents->line_gap = metrics.lineGap;
        return 1;
    });
    // clang-format on
}

hb_bool_t FontFile::readGlyph(hb_font_t*, void* shared, hb_codepoint_t codePoint, hb_codepoint_t* glyph, void*) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, 0, [&]() -> hb_bool_t {
        *glyph = getSharedFace(shared).findGlyph(static_cast<char32_t>(codePoint));
        return *glyph != 0 ? 1 : 0;
    });
    // clang-format on
}

hb_position_t FontFile::readAdvance(hb_font_t*, void* shared, hb_codepoint_t glyph, void*) {
    return platform::BoundaryGuard::run(__func__, 0, [&]() -> hb_position_t { return getSharedFace(shared).measure(glyph).advance; });
}

// The box turns into the width and height of HarfBuzz in 64 bits, and a box past the reach of a font counts as none.
hb_bool_t FontFile::readExtents(hb_font_t*, void* shared, hb_codepoint_t glyph, hb_glyph_extents_t* extents, void*) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, 0, [&]() -> hb_bool_t {
        const FontFace::Glyph measured = getSharedFace(shared).measure(glyph);
        for (const std::int64_t corner : {measured.left, measured.bottom, measured.right, measured.top}) {
            if (std::abs(corner) > kMaxReach) {
                return 0;
            }
        }

        *extents = {.x_bearing = measured.left, .y_bearing = measured.top, .width = measured.right - measured.left, .height = measured.bottom - measured.top};
        return 1;
    });
    // clang-format on
}

hb_bool_t FontFile::drawGlyph(hb_font_t*, void* shared, hb_codepoint_t glyph, hb_draw_funcs_t* funcs, void* data, void*) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, 0, [&]() -> hb_bool_t {
        // A glyph whose box is empty draws nothing, such as a space, so a face of colored glyphs alone is never asked for its outline.
        const FontFace& drawn = getSharedFace(shared);
        const FontFace::Glyph measured = drawn.measure(glyph);
        if (measured.left == measured.right) {
            return 1;
        }

        OutlinePen pen(funcs, data);
        drawn.drawOutline(glyph, pen);
        pen.finish();
        return 1;
    });
    // clang-format on
}

bool FontFile::hasTable(hb_tag_t tag) const {
    const std::unique_ptr<hb_blob_t, decltype(&hb_blob_destroy)> table(hb_face_reference_table(face.get(), tag), &hb_blob_destroy);
    return hb_blob_get_length(table.get()) > 0;
}

bool FontFile::isUsable() const {
    const bool hasOutlines = hasTable(HB_TAG('g', 'l', 'y', 'f')) || hasTable(HB_TAG('C', 'F', 'F', ' ')) || hasTable(HB_TAG('C', 'F', 'F', '2'));
    return glyphCount > 0 && hasTable(HB_TAG('c', 'm', 'a', 'p')) && (hasOutlines || pictured) && lineMetrics.ascender > lineMetrics.descender;
}

bool FontFile::isColored(std::uint32_t glyph) const {
    if (drawnFace) {
        return glyph < glyphCount && drawnFace->measure(glyph).colored;
    }

    return hasLayers(glyph) || (pictured && hb_blob_get_length(getPicture(glyph).get()) > 0);
}

bool FontFile::hasLayers(std::uint32_t glyph) const {
    return hb_ot_color_glyph_has_paint(face.get(), glyph) || hb_ot_color_glyph_get_layers(face.get(), glyph, 0, nullptr, nullptr) > 0;
}

FontFile::Blob FontFile::getPicture(std::uint32_t glyph) const {
    return {hb_ot_color_glyph_reference_png(font.get(), glyph), &hb_blob_destroy};
}

bool FontFile::isDrawable(std::uint32_t glyph) const {
    if (drawnFace || isColored(glyph)) {
        return true;
    }

    const unsigned int total = hb_face_get_table_tags(face.get(), 0, nullptr, nullptr);
    std::vector<hb_tag_t> tags(total);
    unsigned int count = total;
    hb_face_get_table_tags(face.get(), 0, &count, tags.data());
    return GlyphTables::isDrawable(std::span<const std::uint32_t>(tags.data(), count));
}

std::uint32_t FontFile::findGlyph(char32_t codePoint) const noexcept {
    hb_codepoint_t glyph = 0;
    return hb_font_get_nominal_glyph(font.get(), static_cast<hb_codepoint_t>(codePoint), &glyph) ? getHeldGlyph(glyph) : 0;
}

int FontFile::getAdvance(std::uint32_t glyph) const noexcept {
    return hb_font_get_glyph_h_advance(font.get(), glyph);
}

std::optional<hb_glyph_extents_t> FontFile::getExtents(std::uint32_t glyph) const noexcept {
    hb_glyph_extents_t extents{};
    if (!hb_font_get_glyph_extents(font.get(), glyph, &extents) || (extents.width == 0 && extents.height == 0)) {
        return std::nullopt;
    }

    // The box is measured in 64 bits, since its corners may lie past the range of the numbers HarfBuzz gives.
    const std::int64_t left = extents.x_bearing;
    const std::int64_t top = extents.y_bearing;
    const std::int64_t right = left + extents.width;
    const std::int64_t bottom = top + extents.height;
    const std::int64_t reach = std::max({std::abs(left), std::abs(top), std::abs(right), std::abs(bottom)});
    if (reach > kMaxReach) {
        return std::nullopt;
    }

    return extents;
}

} // namespace haylen::text
