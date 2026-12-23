#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/3d/graphics/Copies3D.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Sphere3D.hpp"

namespace haylen::graphics3d {

// The copies of a batch in blocks of neighbors, so a view picks a level of detail and tests its frustum once for each block instead of once for each copy. The copies keep the numbers that the app gave them, and the order of the blocks only tells where the renderer keeps their records. The copies that mirror the mesh follow the others and share no block with them, and the hidden copies lie in no block.
class CopyBlocks3D final {
  public:
    // The fewest copies of a full block. A block of a batch of more than `kMaxBlocks` times as many copies holds two, four or more times as many, so the count of blocks keeps its bound.
    static constexpr std::size_t kMinCopies = 16;
    static constexpr std::size_t kMaxBlocks = 1024;

    // The sphere around the copies of the block in the space of the batch, the radius of its largest copy, its first copy in the order with the count of its copies, and the level that the views drew it at last.
    struct Block {
        math::Sphere3D bounds{};
        float radius = 0.0F;
        std::uint32_t first = 0;
        std::uint32_t count = 0;
        std::uint8_t level = 0;
    };

    // Takes the copies of a mesh with the sphere. Copies that move keep their order while their blocks stay compact, and a batch that scatters its copies or shows others in every frame sorts them once in many placements and draws by wider blocks until then.
    void place(const Copies3D& copies, const math::Sphere3D& mesh);
    void clear() noexcept;

    [[nodiscard]] bool isEmpty() const noexcept {
        return blocks.empty();
    }
    [[nodiscard]] std::span<const Block> getBlocks() const noexcept {
        return blocks;
    }

    // Whether the blocks are wider than an order of their own would make them, so the copies take another placement in the next frame even where they stand still.
    [[nodiscard]] bool isWaiting() const noexcept {
        return waiting;
    }

    // The numbers of the copies that show, in the order of the blocks, and how many of them come before the first one that mirrors the mesh.
    [[nodiscard]] std::span<const std::uint32_t> getOrder() const noexcept {
        return order;
    }
    [[nodiscard]] std::uint32_t getStraightCount() const noexcept {
        return straight;
    }

    // Changes each time the copies take another order, whose blocks have nothing in common with those before.
    [[nodiscard]] std::uint32_t getGeneration() const noexcept {
        return generation;
    }

    // Keeps the level that a view shows each block at, one for each block.
    void keepLevels(std::span<const std::uint8_t> shown) noexcept;

  private:
    // The most placements that a batch waits before its copies take a new order.
    static constexpr std::uint32_t kMaxPatience = 64;

    // The level of a copy that the order did not hold.
    static constexpr std::uint8_t kUnplaced = 0xFF;

    [[nodiscard]] bool keepsOrder(const Copies3D& copies) const noexcept;
    void sort(const Copies3D& copies, const math::Sphere3D& mesh);
    void refill(const Copies3D& copies);
    void noteLevels(std::size_t count);
    void divide();
    void addBlocks(std::uint32_t first, std::uint32_t end, std::uint32_t size);
    float measure(const Copies3D& copies, const math::Sphere3D& mesh) noexcept;
    [[nodiscard]] static bool shows(const Copies3D& copies, std::uint32_t copy, bool mirrored) noexcept;
    [[nodiscard]] static bool isMirrored(const math::Mat4& copy) noexcept;
    [[nodiscard]] static std::uint32_t makeCode(math::Vec3 point, const math::Box3D& box) noexcept;
    [[nodiscard]] static std::uint32_t spreadBits(std::uint32_t value) noexcept;

    std::vector<Block> blocks;
    std::vector<std::uint32_t> order;
    std::uint32_t straight = 0;
    std::uint32_t generation = 0;

    // The order before the last change and the level that each copy drew at in it, or `kUnplaced`, which the new blocks start from.
    std::vector<std::uint32_t> previous;
    std::vector<std::uint8_t> levels;

    // The sum of the radii of the blocks right after the sort, how many placements passed since, how many must pass before the next sort, and whether the blocks wait for it.
    float compactness = 0.0F;
    std::uint32_t age = 0;
    std::uint32_t patience = 1;
    bool waiting = false;
};

} // namespace haylen::graphics3d
