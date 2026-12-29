#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "2d/physics/TileLattice2D.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/math/Polygon2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// The collision of one tile layer on the compound of one static body, whose filter every part takes. The solid shapes of touching cells merge into outlines that become chain loops, solid from the outside, so bodies slide along floors, walls and slopes without catching on the joints between tiles, in every orientation of a map. The layer traces its outlines in blocks of the world, so a change of cells costs the blocks that they touch, each once, however large the ground is. An outline that comes out as it was keeps its shape on the body with its contacts.
class TileLayerCollision2D final {
  public:
    // What a cell holds: whether its collision covers the whole cell of the lattice, the closed outlines of its other solid shapes in world units, which merge with the cells they touch, and the children that stay apart on the body, such as sensors, lines and one-way platforms.
    struct Cell {
        bool full = false;
        std::vector<math::Polygon2D::Outline> outlines{};
        std::vector<CollisionShape2D::Child> parts{};
    };

    TileLayerCollision2D(Body2D owner, std::uint32_t layerId, TileLattice2D cellLattice);

    [[nodiscard]] std::uint32_t getLayerId() const noexcept {
        return layer;
    }
    [[nodiscard]] const Body2D& getBody() const noexcept {
        return body;
    }
    [[nodiscard]] const TileLattice2D& getLattice() const noexcept {
        return lattice;
    }

    // Replaces what a cell holds, and leaves the body and the outlines around the cell for `update`.
    void setCell(int column, int row, Cell value);

    // Traces the outlines of the blocks whose cells changed since the last update into new chains, and gives the body them and the children that those cells keep apart in one change. Returns how many blocks it traced.
    std::size_t update();

  private:
    // A child of the compound of the body with the id that names it for as long as it is there, its index in the compound now and its shape.
    struct Attached {
        std::uint64_t id = 0;
        std::uint32_t index = 0;
        std::shared_ptr<const CollisionShape2D> shape;
    };

    // A cell with the ids of the children of the body that it added.
    struct Stored {
        Cell cell;
        std::vector<std::uint64_t> children{};
    };

    // Whether each cell of an area is full, with an empty cell around them on every side.
    struct Window {
        tiled::Map2D::CellArea area{};
        int width = 0;
        std::vector<std::uint8_t> full{};

        [[nodiscard]] std::size_t find(int column, int row) const noexcept {
            return static_cast<std::size_t>((row - area.top + 1) * width + column - area.left + 1);
        }
    };

    // A side of a full cell that no other full cell shares, running clockwise on screen around the solid cells, with the next side that starts at the same corner and whether a trace took it.
    struct Side {
        TileLattice2D::Corner start{};
        TileLattice2D::Corner end{};
        int next = -1;
        bool taken = false;
    };

    // The sides of the full cells around a block, listed by the corners where they start, whose places in the list go by rows.
    struct Sides {
        int left = 0;
        int top = 0;
        int width = 0;
        std::vector<int> first{};
        std::vector<Side> sides{};

        [[nodiscard]] std::size_t find(TileLattice2D::Corner corner) const noexcept {
            return static_cast<std::size_t>(corner.y - top) * static_cast<std::size_t>(width) + static_cast<std::size_t>(corner.x - left);
        }
    };

    // A part of an outline between two of its cuts, with the block that holds it.
    struct Piece {
        std::int64_t block = 0;
        CollisionShape2D::Chain chain{};
    };

    // A shape stands out of its cell once it passes the side of the cell by more than this many world units.
    static constexpr float kTouch = 0.01F;
    // The world units by which the shapes of the cells are wider than drawn, two steps of the grid that their union rounds to, and the least that a sharp corner divides its way out by, so it never moves far.
    static constexpr float kOverlap = 0.002F;
    static constexpr float kSharpest = 0.2F;
    // Points of a traced outline that stray less than this many world units from a straight line are dropped, so the wider shapes leave no steps in it.
    static constexpr float kStraightness = 0.005F;

    // The share of a cell within which a point counts as on a line between two blocks, where long outlines are cut, and the share of a tile that a cell beside a block lies away from it at most.
    static constexpr float kCutMargin = 0.0625F;
    static constexpr float kBeside = 0.99F;

    // The places on a unit of the world where an outline may cross a line between two blocks, so both blocks cut it at the same point.
    static constexpr float kCrossingSteps = 1024.0F;

    [[nodiscard]] static std::int64_t key(int column, int row) noexcept;
    [[nodiscard]] static int columnOf(std::int64_t cell) noexcept;
    [[nodiscard]] static int rowOf(std::int64_t cell) noexcept;
    [[nodiscard]] static bool isSolid(const Cell& cell) noexcept;

    // The area around another one whose cells may reach into it or touch its lines, and the area of a block.
    [[nodiscard]] math::Rect2D getReach(const math::Rect2D& area) const noexcept;
    [[nodiscard]] math::Rect2D getArea(std::int64_t block) const noexcept;
    void markBlocks(int column, int row);
    void release(std::int64_t block);
    // Takes out the points of an outline that equal the one before them.
    static void dropRepeats(math::Polygon2D::Outline& outline);
    // Moves the sides of an outline outward until it overlaps the shapes that it touches.
    static void widen(math::Polygon2D::Outline& outline);
    // Lists children that join the body or leave it with the next `changeBody`.
    void detach(std::vector<std::uint64_t>& children);
    void attach(const CollisionShape2D::Child& child, std::vector<std::uint64_t>& children);
    void changeBody();
    void trace(std::int64_t block);

    // Gives the block the shapes of its part of an outline, whole or cut at the lines between the blocks.
    void place(math::Polygon2D::Outline points, std::int64_t block);
    [[nodiscard]] std::vector<Piece> cut(std::span<const math::Vec2> outline) const;
    // Merges the points that stand closer than the shortest piece, as the physics does, which leaves an outline too thin for it with fewer points than a shape needs.
    void mergePoints(std::vector<math::Vec2>& points, bool closed) const;
    // Takes out the cuts that would leave a piece too short for a chain, which then belongs to the piece before it, the same ones wherever the outline starts, so both blocks beside a line keep the same cuts.
    void dropShortPieces(std::span<const math::Vec2> points, std::vector<std::size_t>& cuts) const;

    // The block that holds an outline of the bounds, or none for one that reaches over a line between two blocks. The point decides for an outline along such a line, which both sides hold.
    [[nodiscard]] std::optional<std::int64_t> findBlock(const math::Rect2D& bounds, math::Vec2 inside) const noexcept;
    // The block that holds a piece of an outline between two cuts, where one along a line between two blocks belongs to the block of its solid side.
    [[nodiscard]] std::int64_t findPieceBlock(std::span<const math::Vec2> piece) const noexcept;
    [[nodiscard]] bool isOnBlockLine(math::Vec2 point) const noexcept;
    [[nodiscard]] std::vector<math::Vec2> crossBlockLines(math::Vec2 from, math::Vec2 to) const;

    // Gives the block a polygon or a chain: the one of a block that is traced again when it is the same, and a new one otherwise.
    void place(CollisionShape2D::Geometry geometry, std::vector<std::uint64_t>& children);
    [[nodiscard]] static std::uint64_t hash(const CollisionShape2D::Geometry& geometry) noexcept;
    [[nodiscard]] static bool isSame(const CollisionShape2D::Geometry& first, const CollisionShape2D::Geometry& second) noexcept;
    [[nodiscard]] static std::span<const math::Vec2> getPoints(const CollisionShape2D::Geometry& geometry);
    // Lists the sides of the full cells of a window that no other one of them shares, and traces them into outlines that run clockwise on screen around solid ground and counterclockwise around holes.
    [[nodiscard]] std::vector<Side> collectSides(const Window& window) const;
    [[nodiscard]] static Sides linkSides(std::vector<Side> found);
    [[nodiscard]] std::vector<math::Polygon2D::Outline> traceSides(Sides& sides) const;

    // The side that an outline goes on with at a corner, which has as many sides that start there as sides that end there.
    [[nodiscard]] int pickSide(const Sides& sides, TileLattice2D::Corner before, TileLattice2D::Corner corner) const noexcept;

    Body2D body;
    std::uint32_t layer = 0;
    TileLattice2D lattice;
    // The shortest piece of an outline in world units.
    float shortest = 0.0F;

    // The most world units that any solid shape stands out of its own cell.
    float extent = 0.0F;
    std::unordered_map<std::int64_t, Stored> cells;

    // The children of the body that each block added, by their ids, and the blocks that the next update traces.
    std::unordered_map<std::int64_t, std::vector<std::uint64_t>> blocks;
    std::unordered_set<std::int64_t> changed;

    // Every child that the layer added, in the order of their ids and of their indices alike, whose last ones wait in `arriving` to join the body, and the ids of the children that wait to leave it.
    std::vector<Attached> attached;
    std::vector<CollisionShape2D::Child> arriving;
    std::vector<std::uint64_t> departing;
    std::uint64_t nextChild = 1;

    // The children of the blocks that an update traces again, by the hashes of their points, which leave the body when no outline takes them.
    std::unordered_multimap<std::uint64_t, std::uint64_t> leaving;
};

} // namespace haylen::physics2d
