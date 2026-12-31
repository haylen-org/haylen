#include "haylen/text/TrueTypeFont.hpp"

#include <array>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>

#include <hb.h>

#include "haylen/graphics/Device.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/Typesetter.hpp"
#include "text/ColorGlyphImage.hpp"
#include "text/DistanceField.hpp"
#include "text/FaceGlyphImage.hpp"
#include "text/FontFile.hpp"
#include "text/GlyphAtlas.hpp"
#include "text/PictureGlyphImage.hpp"

namespace haylen::text {

// The font file, sized by its em square at the bake size. HarfBuzz reads its outlines and metrics, shapes in font units with a buffer kept for every run and paints color glyphs. The blob of the file owns its bytes, so the images of color glyphs keep them alive after the font.
struct TrueTypeFont::Face {
    // The features that a run without ligatures turns off: the standard and contextual ligatures and the contextual alternates, which programming fonts draw their ligatures with. The required ligatures of a script stay, since its text needs them.
    static constexpr std::array<hb_feature_t, 3> kWithoutLigatures{{
        {.tag = HB_TAG('l', 'i', 'g', 'a'), .value = 0, .start = HB_FEATURE_GLOBAL_START, .end = HB_FEATURE_GLOBAL_END},
        {.tag = HB_TAG('c', 'l', 'i', 'g'), .value = 0, .start = HB_FEATURE_GLOBAL_START, .end = HB_FEATURE_GLOBAL_END},
        {.tag = HB_TAG('c', 'a', 'l', 't'), .value = 0, .start = HB_FEATURE_GLOBAL_START, .end = HB_FEATURE_GLOBAL_END},
    }};

    std::shared_ptr<const FontFile> file;
    float scale = 1.0F;
    std::unique_ptr<hb_buffer_t, decltype(&hb_buffer_destroy)> buffer{hb_buffer_create(), &hb_buffer_destroy};
};

const TrueTypeFont::Options TrueTypeFont::kDefaultOptions{};

// A glyph larger than the largest texture could never be packed, so the bake size and the spread share the limit of the atlas.
const TrueTypeFont::Options& TrueTypeFont::validate(const Options& value, const graphics::Device& graphicsDevice) {
    const int limit = graphicsDevice.getMaxTextureSize();
    const std::string bound = "positive and at most the maximum texture size of " + std::to_string(limit) + ".";
    if (!(value.bakeSize > 0.0F && value.bakeSize <= static_cast<float>(limit))) {
        throw std::invalid_argument("The bake size of a TrueType font must be " + bound);
    }

    if (value.spread <= 0 || value.spread > limit) {
        throw std::invalid_argument("The spread of a TrueType font must be " + bound);
    }

    if (value.atlasSize <= 0 || value.atlasSize > limit) {
        throw std::invalid_argument("The atlas size of a TrueType font must be " + bound);
    }

    if (value.face < 0) {
        throw std::invalid_argument("The face of a TrueType font is an index from 0.");
    }

    return value;
}

std::unique_ptr<TrueTypeFont::Face> TrueTypeFont::open(FontFormat::Decoded decoded, const Options& fontOptions) {
    const auto index = static_cast<unsigned int>(fontOptions.face);
    const unsigned int faces = decoded.face ? 0 : FontFile::countFaces(decoded.bytes);
    if (faces > 0 && index >= faces) {
        throw std::runtime_error("The font data holds " + std::to_string(faces) + (faces == 1 ? " face" : " faces") + ", so it has no face " + std::to_string(index) + ".");
    }

    std::optional<FontFile> file = FontFile::read(std::move(decoded), index);
    if (!file) {
        throw std::runtime_error("Font data is not a valid TrueType or OpenType font.");
    }

    const float scale = fontOptions.bakeSize / static_cast<float>(file->getUnitsPerEm());
    return std::make_unique<Face>(Face{.file = std::make_shared<const FontFile>(std::move(*file)), .scale = scale});
}

// The capital H reaches the cap height, which is the ascent in a font without one.
Font::Metrics TrueTypeFont::readMetrics(const Face& opened, const Options& fontOptions) {
    const FontFile& file = *opened.file;
    const FontFile::LineMetrics& lines = file.getLineMetrics();
    int top = lines.ascender;
    if (const std::uint32_t capital = file.findGlyph('H'); capital != 0) {
        if (const std::optional<hb_glyph_extents_t> box = file.getExtents(capital)) {
            top = box->y_bearing;
        }
    }

    const std::uint32_t letterO = file.findGlyph('o');
    return {
        .nativeSize = fontOptions.bakeSize,
        .ascent = static_cast<float>(lines.ascender) * opened.scale,
        .lineHeight = static_cast<float>(lines.ascender - lines.descender + lines.lineGap) * opened.scale,
        .capHeight = static_cast<float>(top) * opened.scale,
        .spread = static_cast<float>(fontOptions.spread),
        .counter = letterO != 0 ? DistanceField::measureHole(file, letterO, opened.scale) : 0.0F,
    };
}

TrueTypeFont::TrueTypeFont(graphics::Device& graphicsDevice, std::vector<std::uint8_t> ttf, const Options& fontOptions) : TrueTypeFont(graphicsDevice, open({.bytes = std::move(ttf)}, validate(fontOptions, graphicsDevice)), fontOptions, nullptr) {}

TrueTypeFont::TrueTypeFont(graphics::Device& graphicsDevice, FontFormat::Decoded decoded, const Options& fontOptions, std::shared_ptr<Typesetter> shared) : TrueTypeFont(graphicsDevice, open(std::move(decoded), validate(fontOptions, graphicsDevice)), fontOptions, std::move(shared)) {}

TrueTypeFont::TrueTypeFont(graphics::Device& graphicsDevice, std::unique_ptr<Face> opened, const Options& fontOptions, std::shared_ptr<Typesetter> shared) : Font(readMetrics(*opened, fontOptions), std::move(shared)), face(std::move(opened)), shapingId(getTypesetter()->getShapers().addFont()), device(graphicsDevice), options(fontOptions) {
    atlas = makeAtlas(0);
}

TrueTypeFont::~TrueTypeFont() {
    getTypesetter()->getShapers().releaseFont(shapingId);
}

std::unique_ptr<GlyphAtlas> TrueTypeFont::makeAtlas(std::uint32_t firstPage) const {
    return std::make_unique<GlyphAtlas>(device, face->file, face->scale, options.spread, options.atlasSize, getTypesetter()->getGlyphFields(), firstPage);
}

// The glyphs of the earlier file go with a new atlas, so text queued for drawing before keeps the image it was measured on, and the fields that tasks still build for them reach nothing.
void TrueTypeFont::replace(FontFormat::Decoded decoded) {
    std::unique_ptr<Face> opened = open(std::move(decoded), options);
    const Metrics fresh = readMetrics(*opened, options);
    Shapers& shapers = getTypesetter()->getShapers();
    shapers.releaseFont(shapingId);
    shapingId = shapers.addFont();
    face = std::move(opened);
    glyphs.clear();
    coverage.clear();
    atlas = makeAtlas(atlas->getNextPage());
    change(fresh);
}

const graphics::Texture& TrueTypeFont::getPage(std::size_t index) const {
    if (index >= getPageCount()) {
        throw std::out_of_range("The font has no page " + std::to_string(index + 1) + ".");
    }

    const graphics::Texture* const page = atlas->findTexture(static_cast<std::uint32_t>(index));
    if (page == nullptr) {
        throw std::out_of_range("The font let go of page " + std::to_string(index + 1) + ", which nothing drew for a while. Ask for its glyphs again to find the page that holds them now.");
    }

    return *page;
}

std::size_t TrueTypeFont::getPageCount() const noexcept {
    return atlas->getNextPage();
}

// A glyph of a layout keeps the place it was laid out with while that page lasts, which is the usual case and costs no lookup of the glyph.
Font::Place TrueTypeFont::place(const Layout::Glyph& glyph) {
    if (const graphics::Texture* const page = atlas->draw(glyph.page)) {
        return {.page = page, .source = glyph.source};
    }

    const Glyph& placed = getGlyph(face->file->getHeldGlyph(glyph.index));
    if (!placed.visible || placed.image.isValid()) {
        return {};
    }

    atlas->sync();
    return {.page = atlas->draw(placed.page), .source = placed.source};
}

TrueTypeFont::Coverage TrueTypeFont::cover(char32_t codePoint) {
    const auto [entry, inserted] = coverage.try_emplace(codePoint, Coverage::Missing);
    if (!inserted) {
        return entry->second;
    }

    const std::uint32_t index = face->file->findGlyph(codePoint);
    if (index != 0) {
        entry->second = face->file->isColored(index) ? Coverage::Color : Coverage::Outline;
    }

    return entry->second;
}

bool TrueTypeFont::hasGlyph(char32_t codePoint) {
    return cover(codePoint) != Coverage::Missing;
}

bool TrueTypeFont::hasColorGlyph(char32_t codePoint) {
    return cover(codePoint) == Coverage::Color;
}

// A glyph that the font does not hold becomes the glyph of missing characters, as the ones of HarfBuzz do.
bool TrueTypeFont::shapeByPlugins(const Run& run, std::vector<ShapedGlyph>& shaped) {
    const FontFile& file = *face->file;
    const Shaper::Source source{.id = shapingId, .file = file.getBytes(), .face = static_cast<unsigned int>(options.face), .unitsPerEm = file.getUnitsPerEm(), .glyphCount = file.getGlyphCount()};
    plugged.clear();
    if (!getTypesetter()->getShapers().shape(source, run, plugged)) {
        return false;
    }

    shaped.reserve(shaped.size() + plugged.size());
    for (const Shaper::Glyph& glyph : plugged) {
        shaped.push_back({
            .index = file.getHeldGlyph(glyph.index),
            .cluster = glyph.cluster,
            .advance = glyph.advance * face->scale,
            .offset = {glyph.offset.x * face->scale, -glyph.offset.y * face->scale},
        });
    }

    return true;
}

// HarfBuzz keeps the context around the run for the joining of its ends, and its default cluster level keeps every mark in the cluster of its letter. Without a language it applies no language-specific forms.
void TrueTypeFont::shape(const Run& run, std::vector<ShapedGlyph>& shaped) {
    if (run.pluginShapers && shapeByPlugins(run, shaped)) {
        return;
    }

    hb_buffer_t* buffer = face->buffer.get();
    hb_buffer_clear_contents(buffer);
    hb_buffer_add_utf32(buffer, reinterpret_cast<const std::uint32_t*>(run.text.data()), static_cast<int>(run.text.size()), static_cast<unsigned int>(run.begin), static_cast<int>(run.end - run.begin));
    hb_buffer_set_direction(buffer, run.rightToLeft ? HB_DIRECTION_RTL : HB_DIRECTION_LTR);
    hb_buffer_set_script(buffer, hb_script_from_iso15924_tag(run.script));

    if (!run.language.empty()) {
        hb_buffer_set_language(buffer, hb_language_from_string(run.language.data(), static_cast<int>(run.language.size())));
    }

    if (run.ligatures) {
        hb_shape(&face->file->getFont(), buffer, nullptr, 0);
    } else {
        hb_shape(&face->file->getFont(), buffer, Face::kWithoutLigatures.data(), static_cast<unsigned int>(Face::kWithoutLigatures.size()));
    }

    unsigned int count = 0;
    const hb_glyph_info_t* infos = hb_buffer_get_glyph_infos(buffer, &count);
    const hb_glyph_position_t* positions = hb_buffer_get_glyph_positions(buffer, nullptr);
    shaped.reserve(shaped.size() + count);
    for (unsigned int index = 0; index < count; ++index) {
        const hb_glyph_position_t& position = positions[index];
        shaped.push_back({
            .index = face->file->getHeldGlyph(infos[index].codepoint),
            .cluster = infos[index].cluster,
            .advance = static_cast<float>(position.x_advance) * face->scale,
            .offset = {static_cast<float>(position.x_offset) * face->scale, static_cast<float>(-position.y_offset) * face->scale},
        });
    }
}

// A glyph joins the cache only once it is in the atlas, so a glyph that did not fit fails again rather than drawing nothing. One whose page went keeps its measures and takes a new place.
const Font::Glyph& TrueTypeFont::getGlyph(std::uint32_t index) {
    if (const auto found = glyphs.find(index); found != glyphs.end()) {
        Glyph& known = found->second;
        if (known.visible && !known.image.isValid() && !atlas->holds(known.page)) {
            pack(known, index);
        }

        return known;
    }

    checkIndex(index);
    return glyphs.emplace(index, rasterize(index)).first->second;
}

std::vector<std::vector<math::Vec2>> TrueTypeFont::getOutlines(std::uint32_t index, float tolerance) {
    checkIndex(index);
    return face->file->isColored(index) ? std::vector<std::vector<math::Vec2>>{} : DistanceField::readOutlines(*face->file, index, face->scale, tolerance);
}

void TrueTypeFont::checkIndex(std::uint32_t index) const {
    if (index >= face->file->getGlyphCount()) {
        throw std::out_of_range("The font has no glyph with index " + std::to_string(index) + ".");
    }
}

// The ink of a glyph is the box of its outline, or of what the layers of a color glyph paint, which HarfBuzz measures with y pointing up.
Font::Glyph TrueTypeFont::rasterize(std::uint32_t index) {
    Glyph glyph{.advance = static_cast<float>(face->file->getAdvance(index)) * face->scale};
    if (const std::optional<hb_glyph_extents_t> extents = face->file->getExtents(index)) {
        const float scale = face->scale;
        glyph.ink = {static_cast<float>(extents->x_bearing) * scale, static_cast<float>(-extents->y_bearing) * scale, static_cast<float>(extents->width) * scale, static_cast<float>(-extents->height) * scale};
    }

    if (face->file->isColored(index)) {
        return paintColors(glyph, index);
    }

    pack(glyph, index);
    return glyph;
}

// A glyph without ink, such as a space, takes no place.
void TrueTypeFont::pack(Glyph& glyph, std::uint32_t index) {
    const std::optional<DistanceField> box = DistanceField::measure(*face->file, index, face->scale, options.spread);
    if (!box) {
        return;
    }

    const GlyphAtlas::Place placed = atlas->add(index, *box);
    glyph.page = placed.page;
    glyph.source = {static_cast<float>(placed.region.x), static_cast<float>(placed.region.y), static_cast<float>(placed.region.width), static_cast<float>(placed.region.height)};
    glyph.offset = {static_cast<float>(box->offsetX), static_cast<float>(box->offsetY)};
    glyph.visible = true;
}

// A color glyph draws its own image instead of a distance field, so it takes no room in the atlas. Its box is the extent of what its layers paint, which the bounds of every glyph box apply to.
Font::Glyph TrueTypeFont::paintColors(Glyph glyph, std::uint32_t index) const {
    const std::optional<hb_glyph_extents_t> found = face->file->getExtents(index);
    if (!found || found->width <= 0 || found->height >= 0) {
        return glyph;
    }

    const hb_glyph_extents_t& extents = *found;
    if (const std::shared_ptr<const FontFace>& drawn = face->file->getDrawnFace()) {
        const math::Vec2 size{static_cast<float>(extents.width) * face->scale, static_cast<float>(-extents.height) * face->scale};
        glyph.image = graphics::VectorImage(std::make_unique<FaceGlyphImage>(drawn, index, size));
    } else if (!face->file->hasLayers(index)) {
        const math::Vec2 size{static_cast<float>(extents.width) * face->scale, static_cast<float>(-extents.height) * face->scale};
        glyph.image = graphics::VectorImage(std::make_unique<PictureGlyphImage>(face->file->getPicture(index), size));
    } else {
        glyph.image = graphics::VectorImage(std::make_unique<ColorGlyphImage>(face->file->getFont(), index, extents, face->scale));
    }

    glyph.source = {0.0F, 0.0F, glyph.image.getSize().x, glyph.image.getSize().y};
    glyph.offset = {static_cast<float>(extents.x_bearing) * face->scale, static_cast<float>(-extents.y_bearing) * face->scale};
    glyph.visible = true;
    return glyph;
}

void TrueTypeFont::sync() {
    atlas->sync();
}

// A glyph whose page went takes its new place first, so it has its field before the draw asks for it.
void TrueTypeFont::finish(const Layout& layout) {
    for (const Layout::Glyph& glyph : layout.glyphs) {
        if (layout.looks[glyph.look].font != this || glyph.image.isValid()) {
            continue;
        }

        if (!atlas->holds(glyph.page)) {
            static_cast<void>(getGlyph(face->file->getHeldGlyph(glyph.index)));
        }

        atlas->hurry(glyph.index);
    }

    atlas->finish();
}

} // namespace haylen::text
