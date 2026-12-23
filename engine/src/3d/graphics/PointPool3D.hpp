#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "3d/graphics/PointImage3D.hpp"
#include "3d/graphics/PointPacker3D.hpp"

namespace haylen::graphics {
class Device;
class Texture;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// The textures that hold the points of the nodes that draw, shared by every point cloud of an engine and counted in its budget of streamed memory. Each one splits into pages, and a page into 8 blocks of 512 points, which nodes of one size share, so nodes that come and go leave no gaps that no other node fits. A node stays in its blocks after its last draw, until another one needs them.
class PointPool3D final {
  public:
    static constexpr std::uint32_t kNone = 0xFFFFFFFFU;
    static constexpr std::size_t kBlockPoints = 512;
    static constexpr std::size_t kPageBlocks = 8;
    static constexpr std::size_t kTexturePages = 84;
    static constexpr std::size_t kTextureBlocks = kTexturePages * kPageBlocks;
    static constexpr std::size_t kTexturePoints = kTextureBlocks * kBlockPoints;
    static constexpr std::size_t kTextureBytes = kTexturePoints * PointPacker3D::kPointBytes;

    // The blocks that a node of so many points takes: 1, 2, 4 or 8.
    [[nodiscard]] static constexpr std::size_t countBlocks(std::size_t points) noexcept {
        std::size_t blocks = 1;
        while (blocks * kBlockPoints < points) {
            blocks *= 2;
        }

        return blocks;
    }

    // The most of the blocks that a plan gives away, so the pages of a size that few nodes have, and the nodes that leave the views, find room beside it.
    static constexpr std::size_t kPlannedBlocks = kTextureBlocks / 8 * 7;

    // Makes textures or lets go of the last ones, with their nodes. Throws `std::runtime_error` for a device whose textures are smaller.
    void resize(graphics::Device& device, std::size_t count);
    [[nodiscard]] std::size_t getTextureCount() const noexcept {
        return images.size();
    }

    // Finds the first of the blocks for a node and writes it into the place of the node, which it follows until the node leaves: it then holds `kNone`. A node that no plan since `plan` used gives its blocks up, the longest unused first. Returns whether there was room.
    [[nodiscard]] bool take(std::size_t points, std::uint64_t plan, std::uint32_t& place);

    // Tells that a plan uses the node of a block.
    void use(std::uint32_t block, std::uint64_t plan) noexcept;
    void release(std::uint32_t block) noexcept;

    // Counts the nodes that left, so what draws them sees that some did.
    [[nodiscard]] std::uint64_t getDepartures() const noexcept {
        return departures;
    }

    void write(std::uint32_t block, std::span<const std::uint8_t> points);
    [[nodiscard]] PointPacker3D::Packed readPoint(std::uint32_t block, std::size_t point) const noexcept;

    // Hands what changed to the frame that draws next.
    void send(graphics::Device& device);

    [[nodiscard]] static constexpr std::size_t getTextureIndex(std::uint32_t block) noexcept {
        return block / kTextureBlocks;
    }
    [[nodiscard]] const graphics::Texture& getTexture(std::size_t index) const noexcept {
        return images[index]->getTexture();
    }

  private:
    // The layout that `pointcloud3d.glsl` reads: a block of 64 by 24 texels, whose points take three texels one under the other, and 16 blocks side by side.
    static constexpr int kBlockColumns = 64;
    static constexpr int kPointRows = 3;
    static constexpr int kBlockRows = static_cast<int>(kBlockPoints) / kBlockColumns * kPointRows;
    static constexpr int kSideBlocks = 16;
    static constexpr int kWidth = kSideBlocks * kBlockColumns;
    static constexpr int kHeight = static_cast<int>(kTextureBlocks) / kSideBlocks * kBlockRows;

    // The nodes of a page by their first block, whose size in blocks is 0 for an empty page.
    struct Page {
        std::size_t size = 0;
        std::array<std::uint32_t*, kPageBlocks> places{};
        std::array<std::uint64_t, kPageBlocks> uses{};

        // The last plan that used one of its nodes, or 0 for an empty page.
        [[nodiscard]] std::uint64_t getLastUse() const noexcept;
    };

    struct Texel {
        int x = 0;
        int y = 0;
    };

    [[nodiscard]] std::optional<std::uint32_t> findRoom(std::size_t size, std::uint64_t plan);
    void clearPage(std::size_t page) noexcept;
    [[nodiscard]] static Texel getTexel(std::uint32_t block, std::size_t point) noexcept;

    std::vector<std::shared_ptr<PointImage3D>> images;
    std::vector<Page> pages;
    std::uint64_t departures = 0;
};

} // namespace haylen::graphics3d
