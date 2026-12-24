#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "2d/graphics/GpuInstance2D.hpp"
#include "haylen/2d/graphics/Box2D.hpp"
#include "haylen/2d/graphics/Shape2D.hpp"
#include "haylen/graphics/Gradient.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// Lays a `Box2D` out into the boxes that the box program draws, its body, its outline and the boxes of its shadows, and packs each into the records of the instance stream that the program reads at one instance. A box reads two records, or three with a gradient, and a shadow two, and the features of a box choose the variant of the program that draws it, so a box pays only for what it shows.
class BoxInstance2D final {
  public:
    // The features of the box program, one bit each, which name its variants.
    static constexpr std::uint8_t kShapeFeature = 1;
    static constexpr std::uint8_t kSidesFeature = 2;
    static constexpr std::uint8_t kDashedFeature = 4;
    static constexpr std::uint8_t kGradientFeature = 8;
    static constexpr std::size_t kShadowRecords = 2;

    // A continuous corner is a superellipse of this exponent over this many times its radius, which leaves the sides without a kink in their curvature.
    static constexpr float kContinuousExponent = 3.28F;
    static constexpr float kContinuousExtent = 1.52866F;

    // A box laid out in the units of its canvas: its outer edge with the radii and exponents of its corners from the top-left one clockwise, the widths and colors of its sides from the top one clockwise, inside the edge, its fill and the gradients of its fill and its border, which lie over the area.
    struct Part {
        math::Rect2D frame{};
        std::array<math::Vec2, 4> radii{};
        std::array<float, 4> exponents{2.0F, 2.0F, 2.0F, 2.0F};
        std::array<float, 4> widths{};
        std::array<math::Color, 4> colors{};
        math::Color fill = math::Color::transparent();
        const graphics::Gradient* fillGradient = nullptr;
        const graphics::Gradient* borderGradient = nullptr;
        math::Rect2D area{};
        Box2D::BorderStyle style = Box2D::BorderStyle::Solid;
        float dash = 0.0F;
        float gap = 0.0F;
    };

    // The rows of the ramp texture that the gradients of a part take.
    struct Rows {
        float fill = 0.0F;
        float border = 0.0F;
    };

    BoxInstance2D() = delete;

    // Throws `std::invalid_argument` for negative or infinite radii, widths, dashes, gaps, blurs and outline widths, offsets and spreads that are not finite, and an exponent of a superellipse corner outside `Box2D::kMinExponent` to `Box2D::kMaxExponent`.
    static void check(const Box2D& box);

    // Lays out the body of a box over the rectangle: its border inside, across or outside the rectangle by its alignment, with the radii of its corners grown by as much, and every radius shrunk by one share when the corners of a side do not fit it.
    [[nodiscard]] static Part layOut(const math::Rect2D& rect, const Box2D& box);

    // Lays out the outline around a body at its offset, or nothing when the outline has no width or no room.
    [[nodiscard]] static std::optional<Part> layOutOutline(const Part& body, const Box2D::Outline& outline);

    // Returns the box inside the border of a part, which inner shadows fall into, with the radii of its corners shrunk by the widths of their sides.
    [[nodiscard]] static Part getPadding(const Part& body);

    // Tells whether a part draws anything, with a fill, a border or a gradient that shows.
    [[nodiscard]] static bool isVisible(const Part& part) noexcept;

    [[nodiscard]] static std::uint8_t getFeatures(const Part& part) noexcept;

    // Returns the shape that draws a part when the shape program can: round corners alike on both axes that fit the shorter half side, one solid border no wider than that half side, and no gradient.
    [[nodiscard]] static std::optional<Shape2D> asShape(const Part& part) noexcept;

    [[nodiscard]] static std::size_t getRecordCount(std::uint8_t features) noexcept {
        return (features & kGradientFeature) != 0 ? 3U : 2U;
    }

    // Packs a part for the variant of its features, whose quad reaches past its edge by the margin.
    static void pack(std::span<GpuInstance2D> records, const Part& part, std::uint8_t features, float margin, Rows rows);

    // Packs a shadow of a box, whose outer part is the body of the box for an outer shadow and its padding for an inner one. The margin is the size of a pixel, which bounds the blur from below.
    static void packShadow(std::span<GpuInstance2D, kShadowRecords> records, const Part& part, const Box2D::Shadow& shadow, float margin);

    // Returns the box on its canvas that the quad of a box or of a shadow covers.
    [[nodiscard]] static math::Rect2D getBounds(std::span<const GpuInstance2D> records, bool shadow) noexcept;

  private:
    // The center and half size of the box, the margin of its quad and its flags, its fill and border colors, the widths of its sides as shares of its height or width, and the horizontal radii of its corners as shares of its width.
    struct FrameRecord {
        std::array<float, 4> frame;
        std::array<float, 2> form;
        std::uint32_t fill;
        std::uint32_t border;
        std::array<std::uint16_t, 4> widths;
        std::array<std::uint16_t, 4> radiiX;
    };

    // The vertical radii of the corners as shares of the height, their exponents as half floats, the colors of the sides, and the dash, the gap and 1 for dots.
    struct CornerRecord {
        std::array<std::uint16_t, 4> radiiY;
        std::array<std::uint16_t, 4> exponents;
        std::array<std::uint32_t, 4> sides;
        std::array<float, 4> dash;
    };

    // Where the gradients of the fill and the border lie on the box and the kinds and rows of both.
    struct PaintRecord {
        std::array<float, 4> fill;
        std::array<float, 4> border;
        std::array<float, 4> paints;
    };

    // The vertical radii and exponents of the corners, and the offset, deviation and spread of the shadow.
    struct ShadowRecord {
        std::array<std::uint16_t, 4> radiiY;
        std::array<std::uint16_t, 4> exponents;
        std::array<float, 4> shadow;
        std::array<std::uint8_t, 16> unused;
    };

    static constexpr float kInsetFlag = 1.0F;

    [[nodiscard]] static std::uint16_t unorm16(float value) noexcept;
    [[nodiscard]] static float exponentOf(const Box2D::Corner& corner) noexcept;

    // Shrinks every radius of the frame by one share when the radii of a side reach past it, and makes a corner without a radius on one axis sharp.
    static void fitRadii(const math::Rect2D& frame, std::array<math::Vec2, 4>& radii) noexcept;

    // Returns where a gradient lies on a box centered at the center, for the box program, with its kind, 4 more when dithered.
    [[nodiscard]] static std::array<float, 4> placeGradient(const graphics::Gradient& gradient, const math::Rect2D& area, math::Vec2 center) noexcept;
    [[nodiscard]] static float kindOf(const graphics::Gradient* gradient) noexcept;
    [[nodiscard]] static FrameRecord makeFrame(const Part& part, float margin, float flags) noexcept;
};

} // namespace haylen::graphics2d
