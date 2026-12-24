#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/navigation/SourceGeometry3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/RayHit3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::terrain3d {

// A terrain of heights on a square grid, in meters: `resolution` samples along x and along z, `size` meters from the first sample to the last on each axis, and `position` at the sample of the smallest x and z, whose height adds to every sample. Each cell splits into two triangles along the diagonal from its corner of the smallest x and z, the triangles that 3D physics collides with, and a triangle with a hole at one of its corners is missing. Each sample also keeps the weights of the paint layers, which add up to 255, and the values of the density maps, from 0 to 255, which place vegetation and details.
class Terrain3D final : public std::enable_shared_from_this<Terrain3D> {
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

    // How bytes hold heights, in the byte order of the machine: samples of 16 bits, whose 65535 reaches the height of the terrain, or floats of 32 bits in meters.
    enum class HeightFormat : std::uint8_t {
        Uint16,
        Float32,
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

    // The samples of a region and what they hold, row by row from the smallest z, with `layers` weights and `densityMaps` values for each sample. A write leaves the kinds whose list is empty as they are.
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

    // The lowest and highest heights of the samples of a chunk, `holes` above zero when a sample of it is a hole, and the revision of the last change of the ground that its mesh reads, which are its own samples and those one step around it.
    struct Range {
        float minimum = 0.0F;
        float maximum = 0.0F;
        std::uint32_t holes = 0;
        std::uint32_t revision = 0;
    };

    // A block of samples, from the one of its smallest x and z.
    struct Block {
        int column = 0;
        int row = 0;
        int columns = 0;
        int rows = 0;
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

    static void describe(core::TypeBuilder<Terrain3D>& type);

    // Throws `std::invalid_argument` for options out of their ranges.
    explicit Terrain3D(const Options& value);

    // Throws `std::invalid_argument` for options out of their ranges, as the constructor does.
    static void check(const Options& candidate);

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // Moves the sample of the smallest x and z to the point, such as with the origin of a large world, while the samples and the meshes of the chunks stay as they are. Throws `std::invalid_argument` for a point that is not finite.
    void setPosition(math::Vec3 value);

    // Takes the samples and every other option of another terrain and stays in its place. Every revision grows, so whatever follows the terrain takes it again.
    void assign(const Terrain3D& other);

    // The meters between two samples.
    [[nodiscard]] float getSpacing() const noexcept {
        return spacing;
    }

    // The box around every sample.
    [[nodiscard]] math::Box3D getBounds() const noexcept;

    // Grows with every change of the samples, their weights and their density.
    [[nodiscard]] std::uint32_t getRevision() const noexcept {
        return revision;
    }

    // The revision of the last change of the heights or the holes, which the meshes and the colliders of the terrain follow, while painting leaves it as it is.
    [[nodiscard]] std::uint32_t getShapeRevision() const noexcept {
        return ranges.back().front().revision;
    }

    // Takes every height, row by row from the smallest z, in meters or as samples of 16 bits. Throws `std::invalid_argument` for a count that is not the square of the resolution or a height that is not finite or lies past `kMaxHeight`.
    void setHeights(std::span<const float> meters);
    void setHeights(std::span<const std::uint16_t> samples);
    void setHeights(std::span<const std::uint8_t> bytes, HeightFormat format);

    [[nodiscard]] std::span<const float> getHeights() const noexcept {
        return heights;
    }

    // Reads and writes the height of one sample in meters above the position. Throws `std::out_of_range` for a sample past the grid.
    [[nodiscard]] float getSample(int column, int row) const;
    void setSample(int column, int row, float meters);

    void setHole(int column, int row, bool hole);
    [[nodiscard]] bool isHole(int column, int row) const;
    [[nodiscard]] std::size_t getHoleCount() const noexcept;

    // One byte for each sample, row by row from the smallest z, 0 for ground and any other value for a hole, which reads back as 1. Throws `std::invalid_argument` for another count.
    [[nodiscard]] std::span<const std::uint8_t> getHoles() const noexcept {
        return holes;
    }
    void setHoles(std::span<const std::uint8_t> values);

    // The height and the normal of the surface at a point of x and z in meters, or nothing outside the terrain or over a hole.
    [[nodiscard]] std::optional<float> getHeight(float x, float z) const noexcept;
    [[nodiscard]] std::optional<math::Vec3> getNormal(float x, float z) const noexcept;

    // The first triangle that the ray hits from above or below, or nothing.
    [[nodiscard]] std::optional<math::RayHit3D> raycast(const math::Ray3D& ray) const noexcept;

    // Reads the samples of a region. Throws `std::invalid_argument` for a region without samples or past the grid. A caller that reads in every frame hands over the same edit, whose storage the read reuses.
    [[nodiscard]] Edit readRegion(const Block& region) const;
    void readRegion(const Block& region, Edit& edit) const;

    // Writes the samples of a region, whose heights are meters above the position, whose weights share out 255 as `setWeights` takes them and whose holes are any value but 0. What the region held before goes into `before`, another edit, whose storage the write reuses, for a caller that wants to undo, and a write without it copies nothing. Throws `std::invalid_argument` for a region without samples or past the grid, a list of another count and a height that `setHeights` refuses, before it changes a sample.
    void writeRegion(const Edit& region, Edit* before = nullptr);

    // The samples that a brush reaches, which is an empty block for a brush outside the terrain. Throws as `applyBrush` does.
    [[nodiscard]] Block findBrushed(const Brush& brush) const;

    // Applies the brush. What the samples that it reaches held before goes into `before` as `writeRegion` does it. Throws `std::invalid_argument` for a brush whose numbers are not finite, whose radius is not above zero or whose layer the terrain does not have.
    void applyBrush(const Brush& brush, Edit* before = nullptr);

    // Writes back the samples of an edit and returns what they held, which undoes the undo. Throws `std::invalid_argument` for an edit that does not fit the terrain.
    Edit undo(const Edit& edit);

    // The weights of the paint layers, `layers` for each sample, and the values of the density maps, `densityMaps` for each sample.
    [[nodiscard]] std::span<const std::uint8_t> getWeights() const noexcept {
        return weights;
    }
    [[nodiscard]] std::span<const std::uint8_t> getDensityValues() const noexcept {
        return density;
    }

    // Takes every weight or every value of the density maps, in the order that the getters give them. The weights of a sample share out 255 as they stand to each other, and a sample whose weights are all 0 shows the first layer. Throw `std::invalid_argument` for another count.
    void setWeights(std::span<const std::uint8_t> values);
    void setDensityValues(std::span<const std::uint8_t> values);

    // The block of whole chunks that holds every weight that changed after the revision, or nothing when none did, so what shows the weights reads only those again.
    [[nodiscard]] std::optional<Block> findPainted(std::uint32_t since) const noexcept;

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
    void addTo(navigation3d::SourceGeometry3D& geometry, std::string_view area = navigation3d::SourceGeometry3D::kGround) const;

  private:
    // The height of the surface over the triangle of a cell that holds a point, with its corners and normal.
    struct Surface {
        float height = 0.0F;
        math::Vec3 normal{};
    };

    // The plane of a triangle of a cell: the height of the corner of the cell with the smallest x and z and how much it changes over one cell along x and along z, which doubles hold without rounding.
    struct Face {
        double corner = 0.0;
        double slopeX = 0.0;
        double slopeZ = 0.0;
    };

    // A ray from the corner of the terrain, with x and z in cells and y in meters.
    struct CellRay {
        math::DVec3 origin{};
        math::DVec3 direction{};
    };

    // The part of a ray inside one triangle of a cell, the one of the corner of the larger z when `alongZ` is set.
    struct Stretch {
        int column = 0;
        int row = 0;
        bool alongZ = false;
        double from = 0.0;
        double to = 0.0;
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
    [[nodiscard]] std::optional<Face> findFace(int column, int row, bool alongZ) const noexcept;
    [[nodiscard]] math::Vec3 getNormal(const Face& face) const noexcept;
    [[nodiscard]] std::optional<double> crossFace(const CellRay& ray, const Stretch& stretch, std::optional<double>& gap) const noexcept;
    [[nodiscard]] double findCellEnd(double origin, double direction, int cell) const noexcept;
    [[nodiscard]] float getFalloff(const Brush& brush, float distance) const noexcept;
    [[nodiscard]] float getNeighborhood(const Edit& before, int column, int row) const noexcept;
    void checkBrush(const Brush& brush) const;
    void checkRegion(const Block& region) const;
    static void checkHeight(float meters);

    // Shares 255 out among the weights of a sample as they stand to each other.
    static void shareWeights(std::span<const std::uint8_t> given, std::span<std::uint8_t> kept) noexcept;
    void paint(std::size_t sample, int layer, float amount, math::Random& random);
    [[nodiscard]] static int roundShare(float value, math::Random& random) noexcept;
    void markPainted(int column, int row, int lastColumn, int lastRow) noexcept;
    void checkBytes(std::size_t given, std::size_t expected, std::string_view what) const;
    void changed(int column, int row, int lastColumn, int lastRow);

    Options options;
    float spacing = 1.0F;
    std::vector<float> heights;
    std::vector<std::uint8_t> holes;
    std::vector<std::uint8_t> weights;
    std::vector<std::uint8_t> density;
    std::vector<std::vector<Range>> ranges;
    // The revision of the last change of the weights in each of the smallest chunks.
    std::vector<std::uint32_t> painted;
    std::uint32_t revision = 0;

    // The samples that a smoothing brush reads while it changes them, whose storage the next one reuses.
    Edit smoothed;
};

} // namespace haylen::terrain3d

namespace haylen::core {

template <> struct EnumNames<haylen::terrain3d::Terrain3D::BrushKind> : EnumTable<haylen::terrain3d::Terrain3D::BrushKind> {
    static constexpr std::array<Entry, 8> kNames{{{"raise", Value::Raise}, {"lower", Value::Lower}, {"smooth", Value::Smooth}, {"flatten", Value::Flatten}, {"paint", Value::Paint}, {"density", Value::Density}, {"hole", Value::Hole}, {"fill", Value::Fill}}};
};

template <> struct EnumNames<haylen::terrain3d::Terrain3D::HeightFormat> : EnumTable<haylen::terrain3d::Terrain3D::HeightFormat> {
    static constexpr std::array<Entry, 2> kNames{{{"uint16", Value::Uint16}, {"float32", Value::Float32}}};
};

} // namespace haylen::core
