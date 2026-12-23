#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <unordered_map>
#include <vector>

#include "haylen/core/LifetimeSource.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontFormat.hpp"
#include "haylen/text/Shaper.hpp"

namespace haylen::text {

// A font of outlines, a TrueType or OpenType font or a face of a font format, shaped by the shapers of its typesetter or by HarfBuzz and rendered through a signed distance field atlas that grows as new glyphs are used, so text stays sharp at any size and takes outlines, weights and soft edges. The glyphs with colors of their own, such as color emoji of the `COLR` table, draw in their own colors as vector images instead.
class TrueTypeFont final : public Font {
  public:
    // The spread is how far in pixels at the bake size the distance field reaches past the edge of a glyph, which bounds outlines, weights, glows and blurred shadows. The bake size, the spread and the atlas size must be positive and at most the maximum texture size of the device. The face picks a font of a collection, a `.ttc` file, by its index from 0, and a file of one font has only the face 0.
    struct Options {
        float bakeSize = 48.0F;
        int spread = 8;
        int atlasSize = 512;
        int face = 0;
    };

    // Reads the font file, which throws `std::runtime_error` when it is not a TrueType or OpenType font or holds no such face, and `std::invalid_argument` for options out of range.
    TrueTypeFont(graphics::Device& graphicsDevice, std::vector<std::uint8_t> ttf, const Options& fontOptions = kDefaultOptions);
    // Reads a file that a font format of `FontFormats` decoded, which picked the face of the options already where the format has faces of its own, and lays its text out by the rules of the typesetter.
    TrueTypeFont(graphics::Device& graphicsDevice, FontFormat::Decoded decoded, const Options& fontOptions = kDefaultOptions, std::shared_ptr<Typesetter> shared = nullptr);
    ~TrueTypeFont() override;

    [[nodiscard]] bool isDistanceField() const noexcept override {
        return true;
    }
    [[nodiscard]] bool hasGlyph(char32_t codePoint) override;
    [[nodiscard]] bool hasColorGlyph(char32_t codePoint) override;
    void shape(const Run& run, std::vector<ShapedGlyph>& shaped) override;

    // Returns a glyph, which adds it to the atlas the first time, or makes the vector image of a color glyph. An index the font does not have throws `std::out_of_range`, and a glyph that no atlas the device allows can hold throws `std::runtime_error`.
    [[nodiscard]] const Glyph& getGlyph(std::uint32_t index) override;
    [[nodiscard]] std::size_t getPageCount() const noexcept override {
        return 1;
    }
    [[nodiscard]] const graphics::Texture& getPage(std::size_t index) const override;

    // Uploads the glyphs added since the last call. An atlas that grew becomes a new texture, so text queued for drawing before keeps the image its coordinates were measured on.
    void sync() override;
    [[nodiscard]] std::vector<std::vector<math::Vec2>> getOutlines(std::uint32_t index, float tolerance) override;

    // Reads a changed font file in place of the one the font has, with the same options, such as when hot reload sees the file saved, so text laid out with the font lays out again with the new glyphs. Throws like the constructor and keeps the font as it was.
    void replace(FontFormat::Decoded decoded);

  private:
    struct Face;

    enum class Coverage : std::uint8_t {
        Missing,
        Outline,
        Color,
    };

    static const Options kDefaultOptions;

    TrueTypeFont(graphics::Device& graphicsDevice, std::unique_ptr<Face> opened, const Options& fontOptions, std::shared_ptr<Typesetter> shared);

    [[nodiscard]] static const Options& validate(const Options& value, const graphics::Device& graphicsDevice);
    [[nodiscard]] static std::unique_ptr<Face> open(FontFormat::Decoded decoded, const Options& fontOptions);
    [[nodiscard]] static Metrics readMetrics(const Face& opened, const Options& fontOptions);

    [[nodiscard]] Coverage cover(char32_t codePoint);
    void checkIndex(std::uint32_t index) const;

    // Shapes a run through the shapers that apps and plugins added, and returns whether one of them took it.
    [[nodiscard]] bool shapeByPlugins(const Run& run, std::vector<ShapedGlyph>& shaped);
    [[nodiscard]] Glyph rasterize(std::uint32_t index);
    [[nodiscard]] Glyph paintColors(Glyph glyph, std::uint32_t index) const;
    void grow();

    // Uploads the whole atlas again, for a GPU device that replaced a lost one.
    void refill();

    std::unique_ptr<Face> face;

    // The id that the shapers know the file of the font by, and the storage that they write their glyphs into.
    std::uint64_t shapingId = 0;
    std::vector<Shaper::Glyph> plugged;
    graphics::Device& device;
    Options options;
    graphics::Texture texture;
    std::unordered_map<std::uint32_t, Glyph> glyphs;
    std::unordered_map<char32_t, Coverage> coverage;
    std::vector<std::uint16_t> atlas;
    int atlasWidth = 0;
    int atlasHeight = 0;
    int cursorX = 1;
    int cursorY = 1;
    int rowHeight = 0;

    // The smallest region of the atlas that holds the glyphs added since the last upload.
    std::optional<graphics::Device::Region> changed;
    core::LifetimeSource lifetime;
};

} // namespace haylen::text
