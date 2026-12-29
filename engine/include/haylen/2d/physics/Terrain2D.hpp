#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionFilter2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/Explosion2D.hpp"
#include "haylen/2d/physics/PhysicsMaterial2D.hpp"
#include "haylen/math/Circle2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

class PhysicsWorld2D;

// Destructible ground stored as a grid of samples from 0 (empty) to 255 (solid), which bitmaps and polygons fill and which shapes and explosions carve. The solid areas become chains on one static body per chunk, traced with marching squares, without the edges that two chunks share inside the ground, so bodies slide over them, and the points between hard samples relax within half a cell, so ground of hard samples follows its slopes instead of the steps of its cells, and `update` rebuilds only the chunks that changed. The terrain owns its bodies and must go before its world.
class Terrain2D final {
  public:
    // The most samples of a terrain.
    static constexpr std::int64_t kMaxSamples = std::int64_t{1} << 24;
    // The sample `(column, row)` lies at `position + (column, row) * cellSize`. Outlines are simplified to within `simplifyTolerance` world units, and chunks are `chunkSize` cells wide and tall, each a static body with the material and filter.
    struct Options {
        int columns = 257;
        int rows = 129;
        float cellSize = 4.0F;
        math::Vec2 position{};
        int chunkSize = 32;
        float simplifyTolerance = 1.0F;
        PhysicsMaterial2D material{};
        CollisionFilter2D filter{};
    };

    // Starts empty. Throws `std::invalid_argument` for fewer than 2 samples on a side, a cell size or chunk size that is not positive, a negative tolerance, a number that is not finite or a material that `PhysicsMaterial2D::validate` refuses.
    Terrain2D(PhysicsWorld2D& owner, const Options& settings);
    ~Terrain2D();

    Terrain2D(const Terrain2D&) = delete;
    Terrain2D& operator=(const Terrain2D&) = delete;

    [[nodiscard]] int getColumns() const noexcept {
        return options.columns;
    }
    [[nodiscard]] int getRows() const noexcept {
        return options.rows;
    }
    [[nodiscard]] float getCellSize() const noexcept {
        return options.cellSize;
    }
    [[nodiscard]] math::Rect2D getBounds() const noexcept;

    // Replaces every sample with values stored row by row, such as the alpha channel of an image. Throws `std::invalid_argument` when the count does not match.
    void setSamples(std::span<const std::uint8_t> values);
    [[nodiscard]] std::span<const std::uint8_t> getSamples() const noexcept {
        return samples;
    }
    // Throws `std::out_of_range` outside the grid.
    [[nodiscard]] std::uint8_t getSample(int column, int row) const;

    // Tells whether the point is inside the solid ground, interpolating between samples.
    [[nodiscard]] bool isSolid(math::Vec2 point) const noexcept;

    // Adds or removes material with soft edges, so outlines follow circles and polygons between samples.
    void fill(const math::Circle2D& circle);
    void fill(std::span<const math::Vec2> polygon);
    void carve(const math::Circle2D& circle);
    void carve(std::span<const math::Vec2> polygon);

    // Carves the crater and applies the blast to the bodies around it. A blast that `Explosion2D::validate` refuses carves nothing.
    std::vector<Explosion2D::Hit> explode(const math::Circle2D& crater, const Explosion2D::Options& blast);

    // Rebuilds the collision of the chunks changed since the last update and returns how many it rebuilt.
    std::size_t update();

    [[nodiscard]] std::size_t getChunkCount() const noexcept {
        return chunks.size();
    }
    [[nodiscard]] std::size_t getDirtyChunkCount() const noexcept;
    // Returns the collision outlines of every chunk as of the last update, in world units, which also draw the ground.
    [[nodiscard]] std::vector<std::vector<math::Vec2>> getOutlines() const;
    // Returns the bodies of the chunks that hold ground. The body of a chunk stays through its updates while the chunk holds ground, with what the app set on it.
    [[nodiscard]] std::vector<Body2D> getBodies() const;

  private:
    static constexpr const char* kFiniteMessage = "The values of a terrain and of the shapes that fill or carve it must be finite numbers.";

    // Smoothing relaxes an outline this many times, which straightens slopes as gentle as one cell in eight.
    static constexpr int kSmoothingPasses = 32;

    struct Chunk {
        Body2D body;
        std::vector<std::vector<math::Vec2>> outlines;
        bool dirty = false;
    };

    struct Span {
        int firstColumn = 0;
        int firstRow = 0;
        int lastColumn = 0;
        int lastRow = 0;
    };

    // Returns the samples near the area, which a stamp may change.
    [[nodiscard]] Span spanAround(const math::Rect2D& area) const noexcept;
    void markDirty(const Span& span) noexcept;
    // Blends a shape into the samples, where `signedDistance` is negative inside the shape.
    void stamp(const math::Circle2D& circle, bool adding);
    void stamp(std::span<const math::Vec2> polygon, bool adding);
    template <typename Distance> void stamp(const math::Rect2D& area, bool adding, Distance&& signedDistance);
    [[nodiscard]] static float distanceToPolygon(std::span<const math::Vec2> polygon, math::Vec2 point) noexcept;

    void rebuild(std::size_t index);
    [[nodiscard]] Span spanOf(std::size_t index) const noexcept;
    void addChains(const std::vector<math::Vec2>& outline, const math::Rect2D& area, const Span& span, CollisionShape2D::Compound& compound) const;
    // Simplifies an outline while keeping the points where it meets the chunk edge, so neighboring chunks still meet.
    [[nodiscard]] std::vector<math::Vec2> simplify(const std::vector<math::Vec2>& outline, const math::Rect2D& area) const;
    [[nodiscard]] std::vector<math::Vec2> smooth(const std::vector<math::Vec2>& outline, const math::Rect2D& area, std::span<const float> field, int width) const;
    [[nodiscard]] float getFreedom(math::Vec2 point, const math::Rect2D& area, std::span<const float> field, int width) const noexcept;

    PhysicsWorld2D& world;
    Options options;
    int chunkColumns = 1;
    int chunkRows = 1;
    std::vector<std::uint8_t> samples;
    std::vector<Chunk> chunks;
};

} // namespace haylen::physics2d
