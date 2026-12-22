#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "2d/graphics/GpuInstance.hpp"
#include "2d/graphics/Program.hpp"
#include "2d/graphics/VectorAtlas.hpp"
#include "haylen/2d/graphics/SpriteInstance.hpp"
#include "haylen/2d/graphics/TextPath2D.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/ColorRun.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/Style.hpp"

namespace haylen::graphics2d {

// Turns laid out text into the instances the renderer draws. Glyphs of distance field fonts go through the text program with their outline, weight, skew and softness, or through the gradient text program with the record of their gradient after their own when their fill has a gradient, while bitmap glyphs, images and filled boxes go through the sprite program, and so do color glyphs, as the rasters of their vector images that the vector atlas keeps at the size they cover. Consecutive instances of one program and texture share a batch, and batches keep the drawing order, so backgrounds, glows and shadows lie under the glyphs. Every paint replaces the batches of the one before and reuses their storage, so painting text that was painted before allocates nothing.
class TextPainter final {
  public:
    struct Batch {
        Program program = Program::Sprite;
        graphics::Texture texture;
        std::vector<GpuInstance> instances;
    };

    // The pixels of a destination in the units of a canvas that does not turn: a point of the canvas lands on the pixel `point * scale + offset`.
    struct PixelGrid {
        math::Vec2 scale{1.0F, 1.0F};
        math::Vec2 offset{};

        [[nodiscard]] float snapX(float x) const noexcept;
        [[nodiscard]] float snapY(float y) const noexcept;
    };

    // The canvas a paint draws into: how many of its pixels one of its units covers, which sizes the rasters of color glyphs, and the frame that draws them, which keeps their atlas pages in use.
    struct Target {
        float pixelsPerUnit = 1.0F;
        std::uint64_t frame = 0;
    };

    TextPainter(graphics::Texture whiteTexture, VectorAtlas& vectorAtlas);

    // Paints a layout of plain text in the color, outline and shadow of the style, stretched and turned by the style as one piece around the position, where its anchor lands, with the characters that the runs of colors cover in their colors. With a grid, text that does not turn puts the left edge and the baseline of every line on whole pixels.
    void paintText(const text::Layout& layout, math::Vec2 position, const text::Style& style, std::span<const text::ColorRun> colors, const Target& canvas, const std::optional<PixelGrid>& grid = std::nullopt);

    // Paints rich text with the top-left of its block at the position, scaled from that corner and with every color multiplied by the tint.
    void paintRichText(const text::Layout& layout, math::Vec2 position, const Target& canvas, math::Vec2 scale = {1.0F, 1.0F}, math::Color tint = math::Color::white());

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
    void followPath(const text::Layout& layout, const TextPath2D& line, math::Vec2 scale);

    // A glyph leans around its baseline, so its pivot sits on the baseline at its left edge.
    [[nodiscard]] SpriteInstance placeGlyph(const text::Layout::Glyph& glyph, math::Vec2 offset, math::Color color, math::Color flash) const noexcept;

    // Returns the weight, the width and the skew of a glyph in the units of the distance field of its font, without an outline or a softness.
    [[nodiscard]] static GpuInstance::TextParameters getParameters(const text::Layout::Look& look, const text::Layout::Glyph& glyph) noexcept;

    void add(Program requested, const graphics::Texture& texture, const GpuInstance& instance);
    void addGradientGlyph(const graphics::Texture& page, const GpuInstance& glyph, const GpuInstance& gradient);
    [[nodiscard]] GpuInstance makeGradient(const text::Layout& layout, const text::Layout::Glyph& glyph, const text::Gradient& gradient) const noexcept;
    void paintPlainLayers(const text::Layout& layout, const text::Style& style, std::span<const text::ColorRun> colors);
    void paintRichLayers(const text::Layout& layout);
    void addColorGlyph(const text::Layout::Glyph& glyph, SpriteInstance instance);
    void paintPlainGlyphs(const text::Layout& layout, const text::Style& style, std::span<const text::ColorRun> colors, Layer layer);

    // The color of the run that covers the character of a glyph, or the color of the style where no run does.
    [[nodiscard]] static math::Color getFillColor(const text::Layout& layout, const text::Layout::Glyph& glyph, const text::Style& style, std::span<const text::ColorRun> colors) noexcept;
    void paintBoxes(const text::Layout& layout, bool underText, math::Color tint);
    void paintBoxOnPath(const math::Rect2D& rect, math::Color color);
    void paintGlows(const text::Layout& layout);
    void paintShadows(const text::Layout& layout);
    void paintOutlines(const text::Layout& layout);
    void paintGlyphs(const text::Layout& layout);

    graphics::Texture white;
    VectorAtlas& vectors;
    Target target;
    std::vector<Batch> batches;
    std::size_t batchCount = 0;
    math::Vec2 blockPosition{};
    math::Vec2 blockOrigin{};
    math::Vec2 blockScale{1.0F, 1.0F};
    float blockRotation = 0.0F;
    math::Color blockTint = math::Color::white();
    std::optional<PixelGrid> pixels;
    float lineShift = 0.0F;

    // The path the text follows, where the left edge of the block lies along it and which baseline of the layout sits on it.
    const TextPath2D* path = nullptr;
    float pathStart = 0.0F;
    float pathBaseline = 0.0F;
};

} // namespace haylen::graphics2d
