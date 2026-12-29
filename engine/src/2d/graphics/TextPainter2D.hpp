#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "2d/graphics/GpuInstance2D.hpp"
#include "2d/graphics/Program2D.hpp"
#include "2d/graphics/VectorAtlas2D.hpp"
#include "haylen/2d/graphics/SpriteInstance2D.hpp"
#include "haylen/2d/graphics/TextPath2D.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/ColorRun.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/Style.hpp"

namespace haylen::graphics2d {

// Turns laid out text into the instances the renderer draws. Glyphs of distance field fonts go through the text program with their outline, weight, skew and softness, or through the gradient text program with the record of their gradient after their own when their fill has a gradient, while bitmap glyphs, images and filled boxes go through the sprite program, and so do color glyphs, as the rasters of their vector images that the vector atlas keeps at the size they cover. Consecutive instances of one program and texture share a batch, and batches keep the drawing order, so backgrounds, glows and shadows lie under the glyphs. Every paint replaces the batches of the one before and reuses their storage, so painting text that was painted before allocates nothing.
class TextPainter2D final {
  public:
    struct Batch {
        Program2D program = Program2D::Sprite;
        graphics::Texture texture;
        std::vector<GpuInstance2D> instances;
    };

    // The pixels of a destination in the units of a canvas that does not turn: a point of the canvas lands on the pixel `point * scale + offset`.
    struct PixelGrid {
        math::Vec2 scale{1.0F, 1.0F};
        math::Vec2 offset{};

        [[nodiscard]] float snapX(float x) const noexcept;
        [[nodiscard]] float snapY(float y) const noexcept;
    };

    // The canvas a paint draws into: how many of its pixels one of its units covers, which sizes the rasters of color glyphs, the frame that draws them, which keeps their atlas pages in use, and the area that shows, outside which a paint leaves its glyphs and boxes out, or nothing where the whole text draws.
    struct Target {
        float pixelsPerUnit = 1.0F;
        std::uint64_t frame = 0;
        std::optional<math::Rect2D> shown{};
    };

    TextPainter2D(graphics::Texture whiteTexture, VectorAtlas2D& vectorAtlas);

    // Paints a layout of plain text in the color, outline and shadow of the style, stretched and turned by the style as one piece around the position, where its anchor lands, with the characters that the runs of colors cover in their colors. With a grid, text that does not turn puts the left edge and the baseline of every line on whole pixels.
    void paintText(const text::Layout& layout, math::Vec2 position, const text::Style& style, std::span<const text::ColorRun> colors, const Target& canvas, const std::optional<PixelGrid>& grid = std::nullopt);

    // Paints rich text with the top-left of its block at the position, scaled from that corner and with every color multiplied by the tint. With a grid, every line starts on whole pixels as a line of plain text does, and a glyph that an effect moves keeps its way from the place of its line.
    void paintRichText(const text::Layout& layout, math::Vec2 position, const Target& canvas, math::Vec2 scale = {1.0F, 1.0F}, math::Color tint = math::Color::white(), const std::optional<PixelGrid>& grid = std::nullopt);

    // Paint text along a path, which the baseline of its first line follows, stretched by the scale along the path and away from it, with every glyph turned by the direction of the path at its middle and the boxes of the text in pieces along the lines of the path.
    void paintTextOnPath(const text::Layout& layout, const TextPath2D& path, const text::Style& style, std::span<const text::ColorRun> colors, const Target& canvas);
    void paintRichTextOnPath(const text::Layout& layout, const TextPath2D& path, const Target& canvas, math::Vec2 scale = {1.0F, 1.0F}, math::Color tint = math::Color::white());

    [[nodiscard]] std::span<const Batch> getBatches() const noexcept {
        return {batches.data(), batchCount};
    }

    // Drops the batches and the textures they hold, such as the images of rich text, keeping their storage for the next paint.
    void clear() noexcept;

  private:
    // The layers plain text draws, from the bottom up.
    enum class Layer : std::uint8_t {
        Shadow,
        Outline,
        Fill,
    };

    // Where a point of the layout lands on the canvas and how the layout turns around it: the whole block turns as one piece, and on a path each piece of the text turns by the direction of the path at its middle.
    struct Frame {
        math::Vec2 local{};
        math::Vec2 position{};
        float rotation = 0.0F;
    };

    [[nodiscard]] Frame getBlockFrame() const noexcept;
    [[nodiscard]] Frame getFrame(float middle) const noexcept;
    [[nodiscard]] bool isOnPath(float middle) const noexcept;
    [[nodiscard]] static float getMiddle(const text::Layout::Glyph& glyph) noexcept;
    [[nodiscard]] math::Vec2 place(math::Vec2 local, const Frame& frame) const noexcept;

    // Works out how far the line of a character moves to start on whole pixels, or the whole block for a character outside every line, which the glyphs and the boxes that follow take.
    void followLine(const text::Layout& layout, std::size_t character) noexcept;

    // Returns the size that a box draws with, at least a pixel of the destination along each side, so a thin line shows wherever it falls between the pixels.
    [[nodiscard]] math::Vec2 getShownSize(math::Vec2 size) const noexcept;

    // Returns where a box draws, with its edges on whole pixels and at least a pixel apart while the text keeps to a grid. A line along the text moves with its line, a background only sideways, so the ones of two lines still meet, and the parts of a table and the rules not at all.
    [[nodiscard]] math::Rect2D placeBox(const text::Layout& layout, const text::Layout::Box& box) noexcept;
    void followPath(const text::Layout& layout, const TextPath2D& line, math::Vec2 scale);

    // A glyph leans around its baseline, so its pivot sits on the baseline at its left edge.
    [[nodiscard]] SpriteInstance2D placeGlyph(const text::Layout::Glyph& glyph, math::Vec2 offset, math::Color color, math::Color flash) const noexcept;

    // Returns the weight, the width and the skew of a glyph in the units of the distance field of its font, without an outline or a softness.
    [[nodiscard]] static GpuInstance2D::TextParameters getParameters(const text::Layout::Look& look, const text::Layout::Glyph& glyph) noexcept;

    // The instance of a glyph that shows the place where its image lies now.
    [[nodiscard]] static GpuInstance2D makeGlyph(const text::Font::Place& at, SpriteInstance2D instance, const GpuInstance2D::TextParameters& parameters);

    // Tells whether a quad reaches into the area that shows, leaning by the skew around its pivot.
    [[nodiscard]] bool isShown(const SpriteInstance2D& quad, float skew) const noexcept;

    Batch& add(Program2D requested, const graphics::Texture& texture, const GpuInstance2D& instance);
    void addGlyph(Program2D program, text::Font& font, const text::Layout::Glyph& glyph, const SpriteInstance2D& placed, const GpuInstance2D::TextParameters& parameters);
    void addGradientGlyph(text::Font& font, const text::Layout& layout, const text::Layout::Glyph& glyph, const SpriteInstance2D& placed, const GpuInstance2D::TextParameters& parameters, const text::Gradient& gradient);
    void addBox(const SpriteInstance2D& placed);
    [[nodiscard]] GpuInstance2D makeGradient(const text::Layout& layout, const text::Layout::Glyph& glyph, const text::Gradient& gradient) const noexcept;
    void paintPlainLayers(const text::Layout& layout, const text::Style& style, std::span<const text::ColorRun> colors);
    void paintRichLayers(const text::Layout& layout);
    void addColorGlyph(const text::Layout::Glyph& glyph, SpriteInstance2D instance);
    void paintPlainGlyphs(const text::Layout& layout, const text::Style& style, std::span<const text::ColorRun> colors, Layer layer);

    void paintBoxes(const text::Layout& layout, bool underText, math::Color tint);
    void paintBoxOnPath(const math::Rect2D& rect, math::Color color);
    void paintGlows(const text::Layout& layout);
    void paintShadows(const text::Layout& layout);
    void paintOutlines(const text::Layout& layout);
    void paintGlyphs(const text::Layout& layout);

    graphics::Texture white;
    VectorAtlas2D& vectors;
    Target target;
    std::vector<Batch> batches;
    std::size_t batchCount = 0;

    // The first batch of the layer that paints, such as the outlines of a text, among whose batches a glyph may join an earlier one.
    std::size_t layerStart = 0;
    math::Vec2 blockPosition{};
    math::Vec2 blockOrigin{};
    math::Vec2 blockScale{1.0F, 1.0F};
    float blockRotation = 0.0F;
    math::Color blockTint = math::Color::white();
    std::optional<PixelGrid> pixels;

    // The line that the last glyph or box lay in, with the baseline it has in the layout and how far it moves to start on whole pixels.
    const text::Layout::Line* currentLine = nullptr;
    float lineBaseline = 0.0F;
    math::Vec2 lineShift{};

    // The path the text follows, where the left edge of the block lies along it and which baseline of the layout sits on it.
    const TextPath2D* path = nullptr;
    float pathStart = 0.0F;
    float pathBaseline = 0.0F;
};

} // namespace haylen::graphics2d
