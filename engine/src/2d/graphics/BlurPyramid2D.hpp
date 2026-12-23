#pragma once

#include <array>
#include <cstddef>

#include "2d/graphics/BlurDraw2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// The sizes that a progressive blur shrinks an image into and blurs, each half as large as the one before from half the size of the image on, and the atlas that holds them side by side: the first size at its left and the smaller ones under each other at its right. Every size blurs over the same number of its own texels, so each one holds about twice the blur of the size before it, and a pixel mixes the two sizes around its radius.
class BlurPyramid2D final {
  public:
    static constexpr std::size_t kLevels = 8;

    // No size is smaller than this many texels across, and the blur of each size steps by this share of its texels between the nine taps of the filter program.
    static constexpr int kSmallest = 4;
    static constexpr float kSpacing = 0.5F;

    // A blur of a radius has a deviation of about this share of it.
    static constexpr float kDeviation = 0.42F;

    // The texels of the smallest size that a blur reads around what it writes.
    static constexpr float kMargin = 8.0F;

    // The uniform block of the program `progressive`, laid out under the std140 rules.
    struct Params {
        using Vector = std::array<float, 4>;

        Vector across{};
        Vector down{};
        Vector shape{};
        Vector settings{};
        Vector boxAcross{};
        Vector boxDown{};
        Vector base{};
        std::array<Vector, kLevels> steps{};
        std::array<Vector, kLevels> slots{};
    };

    // The pixels of the image that a bounded blur keeps to, and whether it leaves what lies past them sharp or goes on over it, as a glass whose refraction reaches past its shape needs.
    struct Box {
        math::Rect2D pixels{};
        bool leavesRest = false;
    };

    // Returns the variance in pixels of the image of the blur that a pixel reads from a size.
    [[nodiscard]] static float getVariance(std::size_t level) noexcept;

    // Returns how many sizes an image needs until one blurs over the radius, as many as it holds for a larger one, and none for a radius of 0.
    [[nodiscard]] static std::size_t getLevelCount(int width, int height, float radius) noexcept;

    // Returns the size in texels of a level of an image, and the pixels of the atlas that hold it.
    [[nodiscard]] static math::Vec2 getLevelSize(int width, int height, std::size_t level) noexcept;
    [[nodiscard]] static math::Rect2D getSlot(int width, int height, std::size_t level) noexcept;
    [[nodiscard]] static math::Vec2 getAtlasSize(int width, int height, std::size_t levels) noexcept;

    // Returns how many pixels of the image around what a blur writes its sizes read.
    [[nodiscard]] static float getMargin(std::size_t levels) noexcept;

    // Returns the transform that takes shares of a rectangle to its points.
    [[nodiscard]] static math::Transform2D place(const math::Rect2D& area) noexcept;

    // Returns the parameters of a blur of an image of the size through the levels that an atlas of its size holds, where the placement takes the shares of the area of the map to pixels of the image, with the box that a bounded blur keeps to. The placement must have an inverse, and the box a size.
    [[nodiscard]] static Params makeParams(const BlurDraw2D& draw, const math::Transform2D& placement, const Box* box, int width, int height, std::size_t levels, math::Vec2 atlas);

  private:
    // The variance in texels of a size of the nine taps of its blur, with the bilinear reads between them, and of the cubic B-spline that reads it back.
    static constexpr float kKernelVariance = 0.8379F;
    static constexpr float kSplineVariance = 1.0F / 3.0F;

    // Writes the rows that take a point of the image, as a share of its size, to a share of what the placement places, with its size in pixels.
    static void writeRows(const math::Transform2D& placement, math::Vec2 size, Params::Vector& across, Params::Vector& down);
};

} // namespace haylen::graphics2d
