#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "haylen/3d/spatial/Cell3D.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Noise3D.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::procedural3d {

// A world of blocks: every voxel holds the number of its block, and zero is air. The voxels live in cubic chunks that exist only where a block is, so a world grows in every direction, `takeChanges` tells which chunks need a new mesh and `VoxelMesher3D` builds it. The same calls give the same blocks on every platform.
class VoxelVolume3D final {
  public:
    using Block = std::uint16_t;

    static constexpr Block kAir = 0;

    // The meters of each side of a voxel, the voxels along each side of a chunk and the place of the lowest corner of the voxel `(0, 0, 0)`.
    struct Options {
        float voxelSize = 1.0F;
        int chunkSize = 16;
        math::Vec3 origin{};
    };

    // The voxels along the sides of a chunk, the farthest voxel from the first one along each axis, and the most voxels that one call fills.
    static constexpr int kMinChunkSize = 4;
    static constexpr int kMaxChunkSize = 64;
    static constexpr int kMaxCell = spatial3d::Cell3D::kMaxCoordinate;
    static constexpr std::size_t kMaxFill = std::size_t{1} << 26;

    // One layer of the ground, from the top of a column down.
    struct Layer {
        Block block = 1;
        int thickness = 1;
    };

    // Ground from a grid of heights: `width` columns along `x` and `depth` along `z` from the column `(x, z)`, each filled from the voxel `bottom` up to its height in meters above the origin. The heights lie row by row from the smallest `z`, as `math::Noise2D::sampleRows` writes them. The layers fill a column from its top down, and the last one reaches the bottom.
    struct Ground {
        int x = 0;
        int z = 0;
        int width = 0;
        int depth = 0;
        int bottom = 0;
        std::span<const float> heights{};
        std::span<const Layer> layers{};
    };

    // Writes a block where noise rises above `level`, from -1 to 1, in the voxels from `low` to `high` with both of them, such as caves of air or veins of ore. With `replaces` it changes only the voxels of that block. The noise has `frequency` waves in each meter and reads the centers of the voxels.
    struct Veins {
        spatial3d::Cell3D low{};
        spatial3d::Cell3D high{};
        Block block = kAir;
        std::optional<Block> replaces{};
        float level = 0.4F;
        std::uint64_t seed = 0;
        float frequency = 0.05F;
        math::Noise3D::FractalOptions fractal{};
    };

    // Where a ray enters the first block: its voxel, its block, the point and the normal of the face, the distance from the origin of the ray and its share of the length of the ray, which is zero for a ray without end. The voxel in front of the face, where a player places a block, is the voxel plus the normal.
    struct Hit {
        spatial3d::Cell3D cell{};
        Block block = kAir;
        math::Vec3 point{};
        math::Vec3 normal{};
        float distance = 0.0F;
        float fraction = 0.0F;
    };

    // A box of blocks from its lowest voxel in the world, the voxels along `x` next to each other, then the rows along `y` and then the layers along `z`. The outermost voxels of a bordered box belong to the boxes beside it.
    struct Box {
        spatial3d::Cell3D first{};
        spatial3d::Cell3D size{};
        std::span<const Block> blocks{};
        bool isBordered = false;
    };

    // The blocks of one chunk or of a box with the voxels right around it, which its mesh reads, as a copy that a job works on while the world goes on changing.
    class Section final {
      public:
        // The voxels along each axis.
        [[nodiscard]] const spatial3d::Cell3D& getSize() const noexcept {
            return size;
        }

        // The place in the world of the lowest corner of a voxel, the same to the bit from every section that touches it, so their meshes meet without a crack.
        [[nodiscard]] math::Vec3 getCorner(int x, int y, int z) const noexcept {
            return VoxelVolume3D::getCorner(options, {first.x + x, first.y + y, first.z + z});
        }

        // The block of a voxel, counted from the lowest corner. Each coordinate runs from -1 to the size along its axis.
        [[nodiscard]] Block getBlock(int x, int y, int z) const noexcept {
            return blocks[getIndex(x, y, z)];
        }

      private:
        friend class VoxelVolume3D;

        // Starts with air in every voxel.
        Section(const Options& chosen, const spatial3d::Cell3D& lowest, const spatial3d::Cell3D& sides);

        [[nodiscard]] std::size_t getIndex(int x, int y, int z) const noexcept {
            return (static_cast<std::size_t>(z + 1) * (static_cast<std::size_t>(size.y) + 2) + static_cast<std::size_t>(y + 1)) * (static_cast<std::size_t>(size.x) + 2) + static_cast<std::size_t>(x + 1);
        }

        Options options;
        spatial3d::Cell3D first;
        spatial3d::Cell3D size;
        std::vector<Block> blocks;
    };

    // Throws `std::invalid_argument` for a voxel size that is not above zero, a chunk size outside `kMinChunkSize` to `kMaxChunkSize` or an origin that is not finite.
    explicit VoxelVolume3D(const Options& value);

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // The block of a voxel, air where nothing was written.
    [[nodiscard]] Block getBlock(const spatial3d::Cell3D& cell) const noexcept;

    // Every call that writes throws `std::invalid_argument` for a voxel farther than `kMaxCell` from the first one or for more voxels than `kMaxFill`, before it changes anything.
    void setBlock(const spatial3d::Cell3D& cell, Block block);

    // Writes the block in every voxel from `low` to `high` with both of them.
    void fill(const spatial3d::Cell3D& low, const spatial3d::Cell3D& high, Block block);

    // Also throws `std::invalid_argument` for another count of heights than the columns, a height that is not finite, no layer or a layer below one voxel.
    void fillGround(const Ground& ground);

    // Also throws `std::invalid_argument` for a frequency that is not above zero, a level that is not finite or a fractal whose octaves leave the range of a float.
    void fillVeins(const Veins& veins);

    // The chunks that `fillGround` or `fillVeins` works on with these values, as a volume of its own that a job fills while this one goes on changing. Throws as the fill does.
    [[nodiscard]] VoxelVolume3D copyFor(const Ground& ground) const;
    [[nodiscard]] VoxelVolume3D copyFor(const Veins& veins) const;

    // Takes what a job changed between a copy of `copyFor` and the filled one, whose chunks move here whole where nothing changed since the copy. A voxel that changed here meanwhile keeps its block. Throws `std::invalid_argument` for volumes whose chunks have another size.
    void merge(const VoxelVolume3D& copy, VoxelVolume3D&& filled);

    // The chunks with a block, by their layer, row and column.
    [[nodiscard]] std::vector<spatial3d::Cell3D> getChunks() const;

    // Returns the chunks whose mesh changed since the last call, by their layer, row and column, and forgets them. A block at the side of a chunk also changes the mesh of the chunk next to it, and a chunk that lost its last block is among them with an empty mesh.
    [[nodiscard]] std::vector<spatial3d::Cell3D> takeChanges();

    // The blocks of a chunk, the voxels along `x` next to each other, then the rows along `y` and then the layers along `z`, or nothing for a chunk of air, such as to save it or send it to another player.
    [[nodiscard]] std::span<const Block> getChunkBlocks(const spatial3d::Cell3D& chunk) const noexcept;

    // Takes every block of a chunk in the same order. Throws `std::invalid_argument` for another count.
    void setChunkBlocks(const spatial3d::Cell3D& chunk, std::span<const Block> blocks);

    [[nodiscard]] Section copySection(const spatial3d::Cell3D& chunk) const;

    // Copies a box that lives outside a volume, such as the blocks of a plugin, with air around one without a border. Throws `std::invalid_argument` for the options that a volume refuses, a box without a voxel inside its border, another count of blocks than its size, more than `kMaxFill` or a voxel farther than `kMaxCell` from the first one of the world.
    [[nodiscard]] static Section copySection(const Options& value, const Box& box);

    // The chunk of a voxel, the box of a chunk, the voxel that holds a point and the center of a voxel.
    [[nodiscard]] spatial3d::Cell3D getChunkOf(const spatial3d::Cell3D& cell) const noexcept;
    [[nodiscard]] math::Box3D getChunkBounds(const spatial3d::Cell3D& chunk) const noexcept;
    [[nodiscard]] spatial3d::Cell3D getCellAt(math::Vec3 point) const noexcept;
    [[nodiscard]] math::Vec3 getCenter(const spatial3d::Cell3D& cell) const noexcept;

    // The first voxel along the ray that holds a block, besides the skipped ones, such as water that a player digs through. A ray that starts inside such a voxel hits it at once with a normal of zero. The walk crosses only the box of the chunks with a block, however far away the ray starts.
    [[nodiscard]] std::optional<Hit> raycast(const math::Ray3D& ray, std::span<const Block> skipped = {}) const;

  private:
    struct Chunk {
        std::vector<Block> blocks{};
        std::size_t count = 0;
    };

    // The voxels of one chunk that a box of voxels holds, counted from the corner of the chunk with both ends.
    struct Part {
        spatial3d::Cell3D low{};
        spatial3d::Cell3D high{};
    };

    static constexpr int kKeyBits = 21;
    static constexpr int kKeyBias = 1 << 20;

    // The keys of chunks grow by their layer, row and column.
    [[nodiscard]] static std::uint64_t getKey(const spatial3d::Cell3D& chunk) noexcept;
    [[nodiscard]] static spatial3d::Cell3D getChunk(std::uint64_t key) noexcept;
    template <typename Keys> [[nodiscard]] static std::vector<spatial3d::Cell3D> sortChunks(const Keys& keys);

    // The place of the lowest corner of a voxel.
    [[nodiscard]] static math::Vec3 getCorner(const Options& options, const spatial3d::Cell3D& cell) noexcept {
        return options.origin + math::Vec3{static_cast<float>(cell.x), static_cast<float>(cell.y), static_cast<float>(cell.z)} * options.voxelSize;
    }

    static void check(const Options& value);
    static void check(const spatial3d::Cell3D& low, const spatial3d::Cell3D& high);
    void check(const Veins& veins) const;

    // Counts the voxels under the height of each column of the ground, as the highest one, from below its bottom for a column without any. Throws as `fillGround` does.
    [[nodiscard]] std::vector<int> findTops(const Ground& ground) const;

    // The box of voxels from the lowest one of the ground to its highest top, or nothing for a ground without a voxel.
    [[nodiscard]] static std::optional<Part> getBox(const Ground& ground, std::span<const int> tops);
    [[nodiscard]] VoxelVolume3D copyChunks(const Part& box) const;

    // The part of a chunk that reaches each side where the two lists of its blocks differ, which tells the chunks beside it that change with it.
    [[nodiscard]] Part findSides(std::span<const Block> before, std::span<const Block> after) const;

    // Grows the box of the chunks with a block by one of them, and finds it again once a chunk at its side went.
    void growReach(const spatial3d::Cell3D& chunk) noexcept;
    void refitReach() noexcept;
    void removeChunk(const spatial3d::Cell3D& chunk);

    // Where the ray enters and leaves the box of the chunks with a block, grown by one voxel of air, as distances from its origin, or nothing for one that passes it by.
    [[nodiscard]] std::optional<std::pair<double, double>> clip(const math::Ray3D& ray) const noexcept;
    [[nodiscard]] std::size_t getIndex(int x, int y, int z) const noexcept {
        const auto side = static_cast<std::size_t>(options.chunkSize);
        return (static_cast<std::size_t>(z) * side + static_cast<std::size_t>(y)) * side + static_cast<std::size_t>(x);
    }

    // Asks `write(cell, block)` for the new block of every voxel of a box, chunk by chunk, and stores what changed.
    template <typename Write> void change(const spatial3d::Cell3D& low, const spatial3d::Cell3D& high, const Write& write);
    template <typename Write> void changeChunk(const spatial3d::Cell3D& chunk, const Part& part, const Write& write);
    void markChanged(const spatial3d::Cell3D& chunk, const Part& part);

    Options options;
    std::unordered_map<std::uint64_t, Chunk> chunks{};
    std::unordered_set<std::uint64_t> changes{};
    Part reach{};
    bool isReachStale = false;
};

} // namespace haylen::procedural3d
