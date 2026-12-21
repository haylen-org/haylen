#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "haylen/3d/navigation/NavVolume3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::navigation3d {

// Finds paths through navigation volumes with A* over their cells. A step from a cell enters the next cell at the point of their shared face closest to where it entered the cell before, so a path through large cells of open sky runs as straight as through small ones, and a smooth path then drops every corner a straight line can skip. It keeps its buffers between searches, so a search allocates nothing once they have grown to the volume, and one search object serves any number of volumes on one thread at a time.
class VolumeSearch3D final {
  public:
    // Fills the path from the start to the goal, which has no points and the status `Outside` when the start or the goal is not within the search extents of open space that the filter passes.
    void findPath(const NavVolume3D& volume, math::Vec3 start, math::Vec3 goal, NavVolume3D::Path& path, const NavVolume3D::QueryOptions& options = NavVolume3D::kDefaultQuery);

    // Returns how many cells the last search expanded.
    [[nodiscard]] std::size_t getExpandedCount() const noexcept {
        return expanded;
    }

  private:
    // A cell the search reached: what it cost to get there, the cell it came from, where it entered and whether it was expanded.
    struct Record {
        std::uint32_t cell = 0;
        std::uint32_t parent = kNone;
        float cost = 0.0F;
        math::Vec3 entry;
        bool closed = false;
    };

    struct Open {
        float estimate = 0.0F;
        std::uint32_t record = 0;
    };

    // The record of a cell in the search with the visit it belongs to, so a new search ignores the slots of the one before without clearing them.
    struct Slot {
        std::uint32_t visit = 0;
        std::uint32_t record = 0;
    };

    static constexpr std::uint32_t kNone = 0xFFFFFFFFU;

    // Orders the open set by estimated total cost, then by cell, so equal paths always resolve the same way.
    [[nodiscard]] bool isWorse(const Open& lhs, const Open& rhs) const noexcept;

    void begin(std::size_t cellCount);
    [[nodiscard]] std::uint32_t reach(std::uint32_t cell);
    void push(Open entry);
    [[nodiscard]] Open pop();

    // The point of the face that two cells share closest to a point.
    [[nodiscard]] static math::Vec3 getEntry(const NavVolume3D::State& state, std::uint32_t from, std::uint32_t to, math::Vec3 point) noexcept;

    // Turns the records from the start to the last one into the points of the path, ending at `end`, and drops the corners a straight line skips when the options ask for it.
    void buildPath(const NavVolume3D::State& state, std::uint32_t last, math::Vec3 end, const NavVolume3D::QueryOptions& options, const NavQueryFilter3D& filter, NavVolume3D::Path& path);

    std::vector<Slot> slots;
    std::vector<Record> records;
    std::vector<Open> open;
    std::uint32_t visit = 0;
    std::size_t expanded = 0;

    // The corridor of a path from its start, with its points, where each step from one point to the next crosses one cell of the corridor.
    std::vector<std::uint32_t> corridor;
    std::vector<math::Vec3> corners;
};

} // namespace haylen::navigation3d
