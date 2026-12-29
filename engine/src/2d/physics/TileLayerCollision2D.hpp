#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <unordered_map>
#include <vector>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/math/Polygon2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// The collision of one tile layer on the compound of one static body, whose filter every part takes. The solid shapes of touching cells merge into one region whose outlines become chain loops, solid from the outside, so bodies slide along floors, walls and slopes without catching on the joints between tiles. A change of cells traces again only the regions that they touch, each once, and an outline that comes out as it was keeps its shape on the body with its contacts.
class TileLayerCollision2D final {
  public:
    // What a cell holds: whether its collision covers the whole cell, the closed outlines of its other solid shapes in world units, which merge with the cells they touch, and the children that stay apart on the body, such as sensors, lines and one-way platforms.
    struct Cell {
        bool full = false;
        std::vector<math::Polygon2D::Outline> outlines{};
        std::vector<CollisionShape2D::Child> parts{};
    };

    // Cell `(column, row)` covers the rectangle from `corner + (column, row) * size`.
    TileLayerCollision2D(Body2D owner, std::uint32_t layerId, math::Vec2 corner, math::Vec2 size);

    [[nodiscard]] std::uint32_t getLayerId() const noexcept {
        return layer;
    }
    [[nodiscard]] const Body2D& getBody() const noexcept {
        return body;
    }
    [[nodiscard]] math::Vec2 getOrigin() const noexcept {
        return origin;
    }
    [[nodiscard]] std::size_t getRegionCount() const noexcept {
        return regions.size() - freeRegions.size();
    }

    // Replaces what a cell holds, and leaves the body and the outlines around the cell for `update`.
    void setCell(int column, int row, Cell value);

    // Traces the outlines of the regions whose cells changed since the last update into new chain loops, and gives the body them and the children that those cells keep apart in one change.
    void update();

  private:
    // A child of the compound of the body with the id that names it for as long as it is there, its index in the compound now and its shape.
    struct Attached {
        std::uint64_t id = 0;
        std::uint32_t index = 0;
        std::shared_ptr<const CollisionShape2D> shape;
    };

    // The children of the body that a region or a cell added, by their ids.
    struct Region {
        std::vector<std::int64_t> cells;
        std::vector<std::uint64_t> children;
    };

    struct Stored {
        Cell cell;
        math::Rect2D bounds{};
        std::vector<std::uint64_t> children{};
    };

    // A side of a full cell that borders no other full cell, running clockwise on screen around the solid cells between two corners of the grid.
    struct Edge {
        std::int64_t start = 0;
        std::int64_t end = 0;
        int direction = 0;
        bool traced = false;
    };

    // Regions merge shapes whose bounds come this close, in world units.
    static constexpr float kTouch = 0.01F;
    // Points of a traced outline that stray less than this many world units from a straight line are dropped.
    static constexpr float kStraightness = 0.001F;

    // The cells across a block, at whose lines long outlines are cut, and the share of a cell within which a point counts as on such a line.
    static constexpr int kBlock = 32;
    static constexpr float kCutMargin = 0.0625F;

    // The steps along the grid of the sides of a cell in clockwise order on screen: east along the top, south along the right, west along the bottom and north along the left.
    static constexpr std::array<std::array<int, 2>, 4> kSteps{{{1, 0}, {0, 1}, {-1, 0}, {0, -1}}};

    [[nodiscard]] static std::int64_t key(int column, int row) noexcept;
    [[nodiscard]] static int columnOf(std::int64_t cell) noexcept;
    [[nodiscard]] static int rowOf(std::int64_t cell) noexcept;
    [[nodiscard]] static bool isSolid(const Cell& cell) noexcept;

    [[nodiscard]] bool isFull(int column, int row) const noexcept;
    [[nodiscard]] math::Rect2D cellBounds(int column, int row) const noexcept;
    // Cells whose solid shapes may touch lie at most this many cells apart.
    [[nodiscard]] int getReach() const noexcept;
    void release(std::size_t index);
    // Lists children that join the body or leave it with the next `changeBody`.
    void detach(std::vector<std::uint64_t>& children);
    void attach(const CollisionShape2D::Child& child, std::vector<std::uint64_t>& children);
    void changeBody();
    void gather(std::int64_t seed);

    // Gives the region the shapes of an outline, whole or cut at the lines between the blocks.
    void place(math::Polygon2D::Outline points, Region& region);
    void placePieces(std::span<const math::Vec2> outline, Region& region);
    [[nodiscard]] bool isOnBlockLine(math::Vec2 point) const noexcept;
    [[nodiscard]] std::vector<math::Vec2> crossBlockLines(math::Vec2 from, math::Vec2 to) const;

    // Gives the region a polygon or a chain: the one of a region that is traced again when it is the same, and a new one otherwise.
    void place(CollisionShape2D::Geometry geometry, Region& region);
    [[nodiscard]] static std::uint64_t hash(const CollisionShape2D::Geometry& geometry) noexcept;
    [[nodiscard]] static bool isSame(const CollisionShape2D::Geometry& first, const CollisionShape2D::Geometry& second) noexcept;
    [[nodiscard]] static std::span<const math::Vec2> getPoints(const CollisionShape2D::Geometry& geometry);
    // Traces full cells into outlines that run clockwise on screen around solid ground and counterclockwise around holes.
    [[nodiscard]] std::vector<math::Polygon2D::Outline> traceFullCells(std::span<const std::int64_t> full) const;
    void build(Region& region);

    Body2D body;
    std::uint32_t layer = 0;
    math::Vec2 origin{};
    math::Vec2 cellSize{};
    // The most whole cells any solid shape stands out of its own cell.
    int extent = 0;
    std::unordered_map<std::int64_t, Stored> cells;
    std::unordered_map<std::int64_t, std::size_t> regionOf;
    std::vector<Region> regions;
    std::vector<std::size_t> freeRegions;
    std::vector<std::int64_t> changed;

    // Every child that the layer added, in the order of their ids and of their indices alike, whose last ones wait in `arriving` to join the body, and the ids of the children that wait to leave it.
    std::vector<Attached> attached;
    std::vector<CollisionShape2D::Child> arriving;
    std::vector<std::uint64_t> departing;
    std::uint64_t nextChild = 1;

    // The children of the regions that an update traces again, by the hashes of their points, which leave the body when no outline takes them.
    std::unordered_multimap<std::uint64_t, std::uint64_t> leaving;
};

} // namespace haylen::physics2d
