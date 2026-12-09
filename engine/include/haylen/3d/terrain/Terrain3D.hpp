#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/navigation/SourceGeometry.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/math/Box.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/RayHit3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::terrain3d {

// A terrain of heights on a square grid, in meters: `resolution` samples along x and along z, `size` meters from the first sample to the last on each axis, and `position` at the sample of the smallest x and z, whose height adds to every sample. Each cell splits into two triangles along the diagonal from its corner of the smallest x and z, the triangles that 3D physics collides with, and a triangle with a hole at one of its corners is missing. Each sample also keeps the weights of the paint layers, which add up to 255, and the values of the density maps, from 0 to 255, which place vegetation and details.
class Terrain3D final {
  public:
    // The resolution is a power of two plus one, and `chunkCells`, a power of two, is the side in cells of the smallest chunk that the level of detail draws, so the chunks of each level split the terrain evenly. A sample of 16 bits of 65535 reaches `height` meters.
    struct Options {
        int resolution = 257;
        float size = 256.0F;
        float height = 64.0F;
        math::Vec3 position{};
        int chunkCells = 32;
        int layers = 1;
        int densityMaps = 0;
    };

    // What a brush does: raise or lower the ground, smooth it, flatten it toward the height `target`, paint a layer, raise or lower a density map by the sign of its strength, cut holes or fill them.
    enum class BrushKind : std::uint8_t {
        Raise,
        Lower,
        Smooth,
        Flatten,
        Paint,
        Density,
        Hole,
        Fill,
    };

    // A brush over the circle of `radius` meters around `center`, on x and z, whose outer `falloff` share fades to nothing. The strength is in meters for `raise` and `lower`, a share from 0 to 1 for `smooth`, `flatten` and `paint` and from -1 to 1 for `density`, and the layer names the paint layer or the density map.
    struct Brush {
        BrushKind kind = BrushKind::Raise;
        math::Vec2 center{};
        float radius = 4.0F;
        float strength = 0.5F;
        float falloff = 0.5F;
        float target = 0.0F;
        int layer = 0;
    };

    // The samples of a region and what they held, `layers` weights and `densityMaps` values for each sample, which `undo` writes back.
    struct Edit {
        int column = 0;
        int row = 0;
        int columns = 0;
        int rows = 0;
        std::vector<float> heights{};
        std::vector<std::uint8_t> weights{};
        std::vector<std::uint8_t> density{};
        std::vector<std::uint8_t> holes{};
    };

    // The lowest and highest heights of the samples of a chunk, `holes` above zero when a sample of it is a hole, and the revision of its last change.
    struct Range {
        float minimum = 0.0F;
        float maximum = 0.0F;
        std::uint32_t holes = 0;
        std::uint32_t revision = 0;
    };

    static constexpr int kMinResolution = 3;
    static constexpr int kMaxResolution = 2049;
    static constexpr int kMinChunkCells = 2;
    static constexpr int kMaxChunkCells = 256;
    static constexpr int kMaxLayers = 16;
    static constexpr int kMaxDensityMaps = 16;
    static constexpr int kFullWeight = 255;

    // The highest a sample reaches above or below its position, so the squares of the distances of a terrain stay within floats.
    static constexpr float kMaxHeight = 1.0e6F;

    // Throws `std::invalid_argument` for options out of their ranges.
    explicit Terrain3D(const Options& value);

    // Throws `std::invalid_argument` for options out of their ranges, as the constructor does.
    static void check(const Options& candidate);

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // The meters between two samples.
    [[nodiscard]] float getSpacing() const noexcept {
        return spacing;
    }

    // The box around every sample.
    [[nodiscard]] math::Box getBounds() const noexcept;

    // Grows with every change of the samples.
    [[nodiscard]] std::uint32_t getRevision() const noexcept {
        return revision;
    }

    // Takes every height, row by row from the smallest z, in meters or as samples of 16 bits. Throws `std::invalid_argument` for a count that is not the square of the resolution or a height that is not finite or lies past `kMaxHeight`.
    void setHeights(std::span<const float> meters);
    void setHeights(std::span<const std::uint16_t> samples);

    [[nodiscard]] std::span<const float> getHeights() const noexcept {
        return heights;
    }

    // Reads and writes the height of one sample in meters above the position. Throws `std::out_of_range` for a sample past the grid.
    [[nodiscard]] float getSample(int column, int row) const;
    void setSample(int column, int row, float meters);

    void setHole(int column, int row, bool hole);
    [[nodiscard]] bool isHole(int column, int row) const;
    [[nodiscard]] std::size_t getHoleCount() const noexcept;

    // The height and the normal of the surface at a point of x and z in meters, or nothing outside the terrain or over a hole.
    [[nodiscard]] std::optional<float> getHeight(float x, float z) const noexcept;
    [[nodiscard]] std::optional<math::Vec3> getNormal(float x, float z) const noexcept;

    // The first triangle that the ray hits from above or below, or nothing.
    [[nodiscard]] std::optional<math::RayHit3D> raycast(const math::Ray3D& ray) const noexcept;

    // Applies the brush and returns what the samples it changed held before. Throws `std::invalid_argument` for a brush whose numbers are not finite, whose radius is not above zero or whose layer the terrain does not have.
    Edit applyBrush(const Brush& brush);

    // Writes back the samples of an edit and returns what they held, which undoes the undo. Throws `std::invalid_argument` for an edit that does not fit the terrain.
    Edit undo(const Edit& edit);

    // The weights of the paint layers, `layers` for each sample, and the values of the density maps, `densityMaps` for each sample.
    [[nodiscard]] std::span<const std::uint8_t> getWeights() const noexcept {
        return weights;
    }
    [[nodiscard]] std::span<const std::uint8_t> getDensityValues() const noexcept {
        return density;
    }

    // Throws `std::out_of_range` for a layer, map or sample that the terrain does not have.
    [[nodiscard]] std::uint8_t getWeight(int layer, int column, int row) const;
    [[nodiscard]] std::uint8_t getDensity(int map, int column, int row) const;
    void setDensity(int map, int column, int row, std::uint8_t value);

    // The value of a density map at a point of x and z, from 0 to 1 between its samples, and 0 outside the terrain.
    [[nodiscard]] float sampleDensity(int map, float x, float z) const;

    // The levels of the chunks, from the smallest chunks at level 0 to the one chunk of the whole terrain.
    [[nodiscard]] int getLevelCount() const noexcept {
        return static_cast<int>(ranges.size());
    }
    [[nodiscard]] int getChunksPerSide(int level) const noexcept {
        return (options.resolution - 1) / (options.chunkCells << level);
    }
    [[nodiscard]] const Range& getRange(int level, int column, int row) const;

    // Whether a sample of the block of samples from one corner to the other, both included, is a hole.
    [[nodiscard]] bool hasHole(int column, int row, int lastColumn, int lastRow) const noexcept;

    // The heightfield of 3D physics with the samples, the spacing, the position and the holes of the terrain.
    [[nodiscard]] physics3d::CollisionShape3D::HeightField toHeightField() const;

    // Adds every triangle of the terrain to the geometry of a navigation mesh in the area.
    void addTo(navigation3d::SourceGeometry& geometry, std::string_view area = navigation3d::SourceGeometry::kGround) const;

  private:
    // The height of the surface over the triangle of a cell that holds a point, with its corners and normal.
    struct Surface {
        float height = 0.0F;
        math::Vec3 normal{};
    };

    [[nodiscard]] std::size_t getIndex(int column, int row) const;
    void checkLayer(int layer, int count, std::string_view what) const;
    [[nodiscard]] math::Vec3 getCorner(int column, int row) const noexcept;
    [[nodiscard]] bool isHoleAt(int column, int row) const noexcept {
        return holes[static_cast<std::size_t>(row) * static_cast<std::size_t>(options.resolution) + static_cast<std::size_t>(column)] != 0;
    }
    [[nodiscard]] float getHeightAt(int column, int row) const noexcept {
        return heights[static_cast<std::size_t>(row) * static_cast<std::size_t>(options.resolution) + static_cast<std::size_t>(column)];
    }
    [[nodiscard]] float getDensityAt(int map, int column, int row) const noexcept {
        const std::size_t sample = static_cast<std::size_t>(row) * static_cast<std::size_t>(options.resolution) + static_cast<std::size_t>(column);
        return static_cast<float>(density[sample * static_cast<std::size_t>(options.densityMaps) + static_cast<std::size_t>(map)]);
    }
    [[nodiscard]] std::optional<Surface> findSurface(float x, float z) const noexcept;
    [[nodiscard]] std::optional<float> hitTriangle(const math::Ray3D& ray, math::Vec3 a, math::Vec3 b, math::Vec3 c) const noexcept;
    [[nodiscard]] std::optional<math::RayHit3D> hitCell(const math::Ray3D& ray, int column, int row) const noexcept;
    [[nodiscard]] float getFalloff(const Brush& brush, float distance) const noexcept;
    [[nodiscard]] float getNeighborhood(const Edit& before, int column, int row) const noexcept;
    void checkBrush(const Brush& brush) const;
    [[nodiscard]] Edit capture(int column, int row, int columns, int rows) const;
    void restore(const Edit& edit);
    void paint(std::size_t sample, int layer, float amount);
    void changed(int column, int row, int lastColumn, int lastRow);

    Options options;
    float spacing = 1.0F;
    std::vector<float> heights;
    std::vector<std::uint8_t> holes;
    std::vector<std::uint8_t> weights;
    std::vector<std::uint8_t> density;
    std::vector<std::vector<Range>> ranges;
    std::uint32_t revision = 0;
};

} // namespace haylen::terrain3d

namespace haylen::core {

template <> struct EnumNames<haylen::terrain3d::Terrain3D::BrushKind> {
    using Value = haylen::terrain3d::Terrain3D::BrushKind;

    static constexpr std::array<std::pair<std::string_view, Value>, 8> kNames{{{"raise", Value::Raise}, {"lower", Value::Lower}, {"smooth", Value::Smooth}, {"flatten", Value::Flatten}, {"paint", Value::Paint}, {"density", Value::Density}, {"hole", Value::Hole}, {"fill", Value::Fill}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
