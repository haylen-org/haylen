#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "haylen/2d/graphics/PartColors2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/2d/graphics/SpriteData2D.hpp"
#include "haylen/2d/graphics/SpriteEffect2D.hpp"
#include "haylen/2d/graphics/SpriteFlip2D.hpp"
#include "haylen/2d/graphics/SpriteInstance2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/Gradient.hpp"

namespace haylen::graphics {
class TextureResource;
}

namespace haylen::graphics2d {

// One sprite or glyph as the sprite and text shaders read it from the instance buffer. The four parameter bytes hold the flip bits of a sprite and the range of its texture coordinates in the first byte and how much its tilt shortens it in the fourth, and the outline, the spread of a synthetic bold and the softness of a glyph drawn by the text program, while the third byte is the skew of both. A shape fills a record of the same size with fields of its own.
struct GpuInstance2D {
    // How a glyph looks beyond its color: the outline, the weight and the softness in distance field units, the width of its quad in the same units, which turns the weight into the share of the quad that a synthetic bold spreads the glyph by on each side along its baseline, the skew as a horizontal shift per unit of height above the baseline, and the spread of its field in texels of the atlas, from which the vertex stage finds how far past its box a plain glyph reaches.
    struct TextParameters {
        float outline = 0.0F;
        float weight = 0.0F;
        float width = 0.0F;
        float skew = 0.0F;
        float softness = 0.0F;
        float spread = 0.0F;
    };

    std::array<float, 2> position;
    std::array<float, 2> size;
    std::array<std::uint16_t, 4> uv;
    std::uint32_t color;
    std::uint32_t flash;
    float rotation;
    std::array<std::uint8_t, 4> parameters;
    std::array<float, 2> pivot;

    [[nodiscard]] static GpuInstance2D make(const graphics::TextureResource& texture, const SpriteInstance2D& sprite) noexcept;

    // Packs a glyph, whose pivot lies on its baseline so the skew leans it around the baseline.
    [[nodiscard]] static GpuInstance2D makeGlyph(const graphics::TextureResource& texture, const SpriteInstance2D& glyph, const TextParameters& text) noexcept;

    // Packs the part colors of a recolored sprite into the record that follows its own, which the recolor program reads at the same instance.
    [[nodiscard]] static GpuInstance2D makeParts(const PartColors2D& colors) noexcept;

    // Packs the data of a sprite of a batch into the record that follows its own, which the batch program reads at the same instance.
    [[nodiscard]] static GpuInstance2D makeData(const SpriteData2D& data) noexcept;

    // Packs the gradient of a glyph into the record that follows its own, which the gradient text program reads at the same instance. The position along the gradient at a point of the canvas is the dot product of the point with the axis plus the base, 0 where the first stop holds and 1 where the last one does.
    [[nodiscard]] static GpuInstance2D makeGradient(const text::Gradient& gradient, math::Vec2 axis, float base) noexcept;

    // Packs the effect of a sprite into the record that follows its own, which the effect program reads at the same instance. The reach grows the quad of the sprite by the outline and the glow, as a share of its source of `sourceSize` pixels.
    [[nodiscard]] static GpuInstance2D makeEffect(const SpriteEffect2D& effect, math::Vec2 sourceSize) noexcept;

    // Packs a shape for the shape program, whose quad reaches past the edge of the shape by the margin, so the fade of the edge fits inside it.
    [[nodiscard]] static GpuInstance2D makeShape(const Shape2D& shape, float margin) noexcept;

    // Multiplies the alpha of the colors of a sprite or of a shape, such as by the strength of a distortion draw.
    void fade(float amount) noexcept;
    void fadeShape(float amount) noexcept;

    // Tells whether a shape is a rectangle or a circle, and no ellipse of two radii.
    [[nodiscard]] bool isEvenShape() const noexcept;

    // Tells whether a glyph fills its shape alone, without an outline, a synthetic bold or softness.
    [[nodiscard]] bool isPlainGlyph() const noexcept;

    // Returns the texture of the batch that the record of the data of a sprite names.
    [[nodiscard]] std::size_t getDataTexture() const noexcept;

    // Returns the corners of the quad on its canvas from the top-left one clockwise, where the vertex stage places them, without the skew of italic glyphs.
    [[nodiscard]] std::array<math::Vec2, 4> getCorners() const noexcept;

    // Returns the box on its canvas that a sprite or a glyph may cover: its quad with the skew, and the point it stands on, toward which a tilt shortens the quad.
    [[nodiscard]] math::Rect2D getBounds() const noexcept;

    // Returns the box on its canvas that the quad of a shape covers, with the margin where its edge fades.
    [[nodiscard]] math::Rect2D getShapeBounds() const noexcept;

  private:
    // The dissolve, outline and glow colors, the dissolve, its edge and the size of its noise, the reach of the quad and the outline and glow widths in pixels.
    struct Effect {
        std::array<std::uint32_t, 3> colors;
        std::array<std::uint8_t, 4> amounts;
        std::array<float, 2> reach;
        std::array<float, 2> widths;
        std::array<std::uint8_t, 16> unused;
    };

    // The four numbers of a sprite of a batch and the index of its texture.
    struct DataRecord {
        std::array<float, 4> values;
        float texture;
        std::array<std::uint8_t, 28> unused;
    };

    // The axis and the base of the position along a text gradient, its colors and their offsets. A gradient with fewer stops repeats its last one, which changes nothing past it.
    struct GradientRecord {
        std::array<float, 3> line;
        std::array<std::uint32_t, 4> colors;
        std::array<std::uint16_t, 4> offsets;
        std::array<std::uint8_t, 12> unused;
    };

    // The colors of the red, green, blue and yellow parts in the first bytes of a record.
    struct Parts {
        std::array<std::uint32_t, 4> colors;
        std::array<std::uint8_t, 32> unused;
    };

    // The center, half size and rotation of a shape in canvas units, its softness and margin as half floats, its fill and border colors, its border width as a share of its shorter half side, its sweep and the angle the sweep starts at as shares of a full turn, its flags, and the radii of its corners as shares of its shorter half side.
    struct ShapeRecord {
        std::array<float, 2> center;
        std::array<float, 2> halfSize;
        float rotation;
        std::array<std::uint16_t, 2> reach;
        std::array<std::uint32_t, 2> colors;
        std::array<std::uint16_t, 4> form;
        std::array<std::uint16_t, 4> radii;
    };

    // The outline and the softness reach half the distance field, the spread of a synthetic bold reaches a quarter of the quad and the skew is a signed byte, so zeroed parameters leave a quad untouched.
    static constexpr float kUnsignedRange = 0.5F;
    static constexpr float kSpreadRange = 0.25F;
    static constexpr float kSkewScale = 127.0F;
    static constexpr float kMaximumReach = 0.48F;

    // Texture coordinates inside the texture keep all 16 bits of their precision, while a source that reaches past the texture spreads its coordinates over `2^range` textures, from 0, or centered on 0 when one of them lies below 0. The range and the centering take the bits of the first parameter byte above the flips.
    static constexpr int kRangeShift = 3;
    static constexpr int kMaxRange = 15;
    static constexpr std::uint8_t kCenteredBit = 0x80;

    // The flags of a shape, which the shape program reads from the last number of its form.
    static constexpr std::uint16_t kEllipseFlag = 1;

    [[nodiscard]] static std::uint16_t unorm16(float value) noexcept;
    [[nodiscard]] static std::uint32_t scaleAlpha(std::uint32_t color, float amount) noexcept;
    [[nodiscard]] static std::uint8_t flipBits(SpriteFlip2D flip) noexcept;
    [[nodiscard]] static std::uint8_t unsignedByte(float value, float range) noexcept;
    [[nodiscard]] static std::uint8_t signedByte(float value, float scale) noexcept;
};

} // namespace haylen::graphics2d
