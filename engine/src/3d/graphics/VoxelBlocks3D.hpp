#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "3d/graphics/TraceScene3D.hpp"
#include "haylen/math/DVec3.hpp"

namespace haylen::graphics3d {

// Which blocks of a volume of voxels take their surfaces and their light anew in a frame. The volume holds levels around a point, each of whose voxels are twice as large as those of the level before, in blocks of `kSide` voxels on a side. A level goes along with the point by whole blocks, and its images go around, so every block keeps its voxels in their place and only the blocks that enter change. A block takes its surfaces anew once one that reaches it changes, and the blocks with surfaces take their light one after another until it settles, and then the volume rests.
class VoxelBlocks3D final {
  public:
    // A world as the volume holds it: its surfaces by their places from the origin, with a key that changes with the list and one that changes with their textures, and a key of the lamps and the sky.
    struct World {
        std::span<const TraceScene3D::Surface> surfaces{};
        math::DVec3 origin{};
        std::uint64_t listKey = 0;
        std::uint64_t textureKey = 0;
        std::uint64_t lightKey = 0;
    };

    // A box of blocks, from the first one to the one after the last along each axis, counted from the zero of the world.
    struct Range {
        std::array<std::int64_t, 3> first{};
        std::array<std::int64_t, 3> end{};

        [[nodiscard]] bool isEmpty() const noexcept {
            return first[0] >= end[0] || first[1] >= end[1] || first[2] >= end[2];
        }
    };

    static constexpr int kLevels = 4;
    static constexpr int kSide = 8;

    // The blocks of a level along each axis for voxels along its width, whose height is half of it.
    VoxelBlocks3D(float smallestVoxel, int resolution);

    // Moves the levels to a point of the world.
    void follow(const math::DVec3& point);

    // Picks the blocks of a frame, those with surfaces as many as the count and the empty ones, which cost far less, on top of it. Nothing is picked once the volume rests.
    void plan(const World& world, int most);

    // Takes the last plan back, whose frame failed before the voxels took anything, so the next one picks its blocks again. Comes before the levels move.
    void takeBack() noexcept;

    // Picks no block for a frame, such as one whose world is not ready to read.
    void rest() noexcept;

    // Lets go of everything that the volume holds.
    void clear() noexcept;

    // The blocks of a level that take their surfaces and those that take their light in this frame, each by its place in the level with 8 bits for each axis.
    [[nodiscard]] std::span<const std::int32_t> getFilled(int level) const noexcept {
        return levels[static_cast<std::size_t>(level)].filled;
    }
    [[nodiscard]] std::span<const std::int32_t> getLit(int level) const noexcept {
        return levels[static_cast<std::size_t>(level)].lit;
    }

    [[nodiscard]] const std::array<int, 3>& getCounts() const noexcept {
        return counts;
    }

    // The size in meters of a voxel and of a block of a level.
    [[nodiscard]] double getVoxelSize(int level) const noexcept {
        return voxelSize * static_cast<double>(1 << level);
    }
    [[nodiscard]] double getBlockSize(int level) const noexcept {
        return getVoxelSize(level) * kSide;
    }

    // The blocks around the point that a level covers, and those of them whose voxels hold what the world has there.
    [[nodiscard]] Range getCovered(int level) const noexcept;
    [[nodiscard]] const Range& getHeld(int level) const noexcept {
        return levels[static_cast<std::size_t>(level)].held;
    }

    // The place of a block of the world along an axis of the images.
    [[nodiscard]] int wrap(std::int64_t block, std::size_t axis) const noexcept;

    // Whether the fill went by every block once and enough light followed for the volume to show, however many surfaces go on moving.
    [[nodiscard]] bool isComplete() const noexcept {
        return awaited && *awaited <= 0;
    }

    // Whether the volume holds the world with all the light that it throws back.
    [[nodiscard]] bool isResting() const noexcept {
        return pending == 0 && remaining <= 0;
    }

    // The frames that changed a block, so a reader knows whether the volume holds what it held.
    [[nodiscard]] std::uint64_t getRevision() const noexcept {
        return revision;
    }

    // Whether blocks change in this frame.
    [[nodiscard]] bool isChanging() const noexcept;

  private:
    // The digests of the surfaces that reach a block now and of those that its voxels hold, the key of the textures of the latter, and the last frame that filled it.
    struct Block {
        std::uint64_t wanted = 0;
        std::uint64_t held = kUnknown;
        std::uint64_t textureKey = 0;
        std::uint64_t filledTurn = 0;
    };

    struct Level {
        std::array<std::int64_t, 3> corner{};
        Range held{};
        std::vector<Block> blocks{};
        std::vector<std::int32_t> filled{};
        std::vector<std::int32_t> lit{};
        std::size_t unknown = 0;
    };

    static constexpr std::uint64_t kUnknown = ~std::uint64_t{0};

    // What a plan moves on, as it was before the last one.
    struct Progress {
        std::array<Range, kLevels> held{};
        std::uint64_t listKey = kUnknown;
        std::uint64_t textureKey = kUnknown;
        std::uint64_t lightKey = kUnknown;
        std::size_t fillTurn = 0;
        std::size_t lightTurn = 0;
        std::size_t unvisited = 0;
        std::int64_t remaining = 0;
        std::optional<std::int64_t> awaited{};
    };

    // The share of a block that the point goes past the middle of a level before the level follows.
    static constexpr double kSlack = 0.75;

    // How far around a block, in blocks, a surface changes what its voxels hold, which is the reach of the fill.
    static constexpr float kReach = 0.5F;

    // The price of a block with surfaces, where an empty one costs 1.
    static constexpr int kFullPrice = 8;

    // The blocks that take their light in a frame for each block with surfaces that a frame fills, the rounds of the light after a change, in the last of which nine tenths of the light went around so often that nothing is left to see, and the rounds before the volume shows.
    static constexpr int kLitForEach = 4;
    static constexpr std::int64_t kRounds = 32;
    static constexpr std::int64_t kShownRounds = 4;

    void findWanted(const World& world);
    void fill(int most);
    void light(int most);

    [[nodiscard]] bool isPending(const Block& block) const noexcept {
        return block.held != block.wanted || (block.wanted != 0 && block.textureKey != textureKey);
    }
    [[nodiscard]] static bool isFull(const Block& block) noexcept {
        return block.held != 0 && block.held != kUnknown;
    }

    [[nodiscard]] Progress getProgress() const noexcept;

    // The block of the images that holds a block of the world.
    [[nodiscard]] Block& at(Level& level, const std::array<std::int64_t, 3>& block) const noexcept;

    // The place in its level, with 8 bits for each axis, of the block at a place of the list.
    [[nodiscard]] std::int32_t pack(const Level& level, std::size_t place) const noexcept;

    // The level and the place there of a turn, where the turns go from the widest level to the smallest one.
    [[nodiscard]] Level& findTurn(std::size_t turn, std::size_t& place) noexcept;

    double voxelSize = 0.0;
    std::array<int, 3> counts{};
    std::size_t total = 0;
    std::array<Level, kLevels> levels;
    bool placed = false;
    bool moved = false;

    std::uint64_t listKey = kUnknown;
    std::uint64_t textureKey = kUnknown;
    std::uint64_t lightKey = kUnknown;

    // The blocks that wait for their surfaces, the turns of the fill and of the light over the blocks, the blocks that the fill has yet to go by since the volume began, the blocks with surfaces, those that take their light until the volume rests and until it shows, and the frames that the volume planned.
    std::size_t pending = 0;
    std::size_t fillTurn = 0;
    std::size_t lightTurn = 0;
    std::size_t unvisited = 0;
    std::size_t fullCount = 0;
    std::int64_t remaining = 0;
    std::optional<std::int64_t> awaited;
    std::uint64_t turn = 0;
    std::uint64_t revision = 0;
    Progress beforePlan;
};

} // namespace haylen::graphics3d
