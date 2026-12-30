#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "haylen/2d/lighting/Occluder2D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Circle2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// The signed distance from every point of an area of the world to the nearest edge of the shapes of a scene, negative inside closed shapes, kept in a grid of cells. Shaders read it as a texture for soft shadows, glows and outlines through `Renderer2D::drawDistanceField`, and particles collide with it. A build runs on any thread and reuses the storage of the field, so a field that measures its shapes again allocates nothing, while its texture is made and written on the frame thread. Shapes outside the area count through the cells of its border.
class DistanceField2D final {
  public:
    static constexpr int kMinSide = 2;
    static constexpr int kMaxSide = 2048;

    // The distance of the cells of a field without any shape, far beyond any area.
    static constexpr float kFar = 1.0e6F;

    struct Options {
        math::Rect2D area{};
        int columns = 256;
        int rows = 256;
    };

    // The shapes a field measures, in world coordinates: occluders, whose closed ones have an inside and open ones only edges, circles and boxes.
    struct Shapes {
        std::span<const lighting2d::Occluder2D> occluders{};
        std::span<const math::Circle2D> circles{};
        std::span<const math::Rect2D> boxes{};
    };

    // Throws `std::invalid_argument` for an area without size and for a count of columns or rows outside `kMinSide` to `kMaxSide`.
    explicit DistanceField2D(const Options& options);

    // Measures the shapes, replacing what the field held. Throws `std::invalid_argument` for an occluder that `Occluder::validate` refuses, a circle without a positive radius, a box without size and a shape whose numbers are not finite.
    void build(const Shapes& shapes);

    // Begins a build away from the field, on a copy of it that measures its shapes on another thread and that `take` then puts in the place of the field, so the field keeps what it holds until then.
    [[nodiscard]] std::shared_ptr<DistanceField2D> beginBuild();

    // Takes what a copy of `beginBuild` measured, and returns whether it did, since a build that began later and that the field holds already keeps its place.
    bool take(DistanceField2D&& built);

    // Makes the texture of the field on the device the first time and writes the distances of the last build into it afterwards. Call it on the frame thread.
    void upload(graphics::Device& device);

    // The distance at the point, blended between the four cells around it, which outside the area adds the distance to the area. A point that is not a number has a distance that is not a number either.
    [[nodiscard]] float getDistance(math::Vec2 point) const noexcept;

    // The direction away from the nearest shape at the point, or zero where the field is flat and at a point that is not finite.
    [[nodiscard]] math::Vec2 getNormal(math::Vec2 point) const noexcept;

    [[nodiscard]] const math::Rect2D& getArea() const noexcept {
        return area;
    }

    [[nodiscard]] int getColumns() const noexcept {
        return columns;
    }

    [[nodiscard]] int getRows() const noexcept {
        return rows;
    }

    [[nodiscard]] math::Vec2 getCellSize() const noexcept {
        return cellSize;
    }

    // The distances of the cells, row by row from the top, at the centers of the cells.
    [[nodiscard]] std::span<const float> getValues() const noexcept {
        return values;
    }

    // The texture of the last upload, invalid before the first.
    [[nodiscard]] const graphics::Texture& getTexture() const noexcept {
        return image->texture;
    }

  private:
    // The texture of the field with the half floats it holds, which a copy of the field shares.
    struct Image final : graphics::Device::Content {
        void write(graphics::Device& device) override;

        std::vector<std::uint16_t> halves;
        graphics::Texture texture;
    };

    [[nodiscard]] static math::Vec2 nearestOnSegment(math::Vec2 point, math::Vec2 from, math::Vec2 to) noexcept;
    [[nodiscard]] static math::Vec2 nearestOnCircle(math::Vec2 point, const math::Circle2D& circle) noexcept;
    [[nodiscard]] math::Vec2 getCenter(int column, int row) const noexcept;

    // Offers the cells around a point of an edge the nearest point of the edge, through the cells of the border for a point outside the area.
    template <typename Nearest> void seedAround(math::Vec2 point, const Nearest& nearest);

    // Offers every cell the nearest point of an edge, for an edge far longer than the field, whose walk would take more work than the cells.
    template <typename Nearest> void seedEvery(const Nearest& nearest);

    // The steps of the walk along an edge of a length, or nothing for an edge that every cell measures on its own.
    [[nodiscard]] std::optional<int> countSteps(float length) const noexcept;
    void seedSegment(math::Vec2 from, math::Vec2 to);
    void seedCircle(const math::Circle2D& circle);
    void offer(std::size_t cell, math::Vec2 center, math::Vec2 point) noexcept;

    // Carries the nearest points of the cells to their neighbors, forward and then backward over the grid.
    void propagate() noexcept;
    void carry(std::size_t cell, math::Vec2 center, int column, int row) noexcept;

    // Marks the cells whose centers lie inside a closed shape, row by row.
    void markInside(const Shapes& shapes);
    void markSpan(int row, float from, float to) noexcept;

    math::Rect2D area{};
    int columns = 0;
    int rows = 0;
    math::Vec2 cellSize{};
    std::vector<math::Vec2> nearest;
    std::vector<float> squared;
    std::vector<std::uint8_t> inside;
    std::vector<float> values;
    std::vector<float> crossings;
    std::shared_ptr<Image> image = std::make_shared<Image>();

    // The builds that began, the number of the build that the field holds and, in a copy of `beginBuild`, the number of its build.
    std::uint64_t begun = 0;
    std::uint64_t held = 0;
    std::uint64_t taking = 0;
};

} // namespace haylen::graphics2d
