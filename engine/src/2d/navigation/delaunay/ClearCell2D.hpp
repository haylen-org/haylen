#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "haylen/math/Segment2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::navigation2d::delaunay {

// The parts of one triangle that an agent of a radius reaches without leaving it. The walls near the triangle block parts of its sides and may block the way between two of them, so the open parts of the sides fall into regions, and an agent crosses the triangle only between the openings of one region.
class ClearCell2D final {
  public:
    // A part of a side that no wall blocks, in shares of the side, and its region.
    struct Opening {
        std::uint8_t side = 0;
        float low = 0.0F;
        float high = 1.0F;
        std::uint32_t region = 0;
    };

    // The region of a place that no opening leads to.
    static constexpr std::uint32_t kNoRegion = 0xFFFFFFFFU;

    // Takes the triangle, whose sides may have no length, the walls near it and the distance an agent keeps from them.
    void build(const std::array<math::Vec2, 3>& triangle, std::span<const math::Segment2D> walls, float clearance);

    [[nodiscard]] std::span<const Opening> getOpenings() const noexcept {
        return openings;
    }
    [[nodiscard]] std::uint32_t getRegionCount() const noexcept {
        return regionCount;
    }
    [[nodiscard]] bool isBlocked() const noexcept {
        return !blocks.empty();
    }
    [[nodiscard]] math::Vec2 getPoint(std::uint8_t side, float share) const noexcept;

    // The region of the opening closest to the point, or `kNoRegion` for a triangle without openings.
    [[nodiscard]] std::uint32_t findClosestRegion(math::Vec2 point) const noexcept;

    // The region of the opening of a side that holds the share of it, or `kNoRegion`.
    [[nodiscard]] std::uint32_t findRegionAt(std::uint8_t side, float share) const noexcept;

    [[nodiscard]] const std::array<math::Vec2, 3>& getCorners() const noexcept {
        return corners;
    }
    [[nodiscard]] std::span<const math::Segment2D> getWalls() const noexcept {
        return near;
    }
    [[nodiscard]] float getDistance() const noexcept {
        return distance;
    }

  private:
    // The part of a side that one wall blocks, with the index of that wall among the walls that block a part of any side.
    struct Block {
        std::uint8_t side = 0;
        float low = 0.0F;
        float high = 0.0F;
        std::uint32_t wall = 0;
    };

    // Where two walls come closest: their distance and the point in the middle.
    struct Approach {
        float distance = 0.0F;
        math::Vec2 middle;
    };

    // Returns the part of the segment from `start` along `direction` that lies closer than the clearance to the wall, in shares of the direction, or nothing.
    [[nodiscard]] static std::optional<std::pair<float, float>> findBlock(math::Vec2 start, math::Vec2 direction, const math::Segment2D& wall, float clearance) noexcept;
    [[nodiscard]] static Approach findApproach(const math::Segment2D& lhs, const math::Segment2D& rhs) noexcept;
    [[nodiscard]] static std::uint32_t findRoot(std::vector<std::uint32_t>& groups, std::uint32_t item) noexcept;
    static void unite(std::vector<std::uint32_t>& groups, std::uint32_t lhs, std::uint32_t rhs) noexcept;

    [[nodiscard]] bool isInside(math::Vec2 point) const noexcept;
    void addOpenings();
    void joinWalls();
    void splitRegions();
    [[nodiscard]] bool isSeparated(const Opening& lhs, const Opening& rhs);

    std::array<math::Vec2, 3> corners{};
    float distance = 0.0F;
    std::vector<math::Segment2D> near;
    std::vector<Block> blocks;
    std::vector<Opening> openings;
    std::uint32_t regionCount = 0;

    // The walls that block the triangle together, and which arcs between two openings each group of them touches.
    std::vector<std::uint32_t> groups;
    std::vector<std::uint8_t> touched;
};

} // namespace haylen::navigation2d::delaunay
