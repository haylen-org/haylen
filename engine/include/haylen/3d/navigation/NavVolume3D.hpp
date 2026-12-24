#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/navigation/NavQueryFilter3D.hpp"
#include "haylen/3d/navigation/SourceGeometry3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/RayHit3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::navigation3d {

class VolumeBaker3D;
class VolumeSearch3D;

// A navigation volume of 3D: the open space of a world for agents that fly or swim, as a sparse octree of voxels baked from a `SourceGeometry3D` for one radius of agent. Open space far from the geometry stays in large cells and only the space near it splits down to voxels, so a sky of a kilometer costs a few cells. Every open cell lies at least the radius of the agent from the geometry, so a path that keeps to open cells never scrapes a wall. The marked volumes of the geometry name the areas of the space inside them, such as `water`, and the area `none` closes the space inside, while the rest of the open space is the area `open`. Queries search the cells on the frame thread or on the task pool, since the cells never change after the bake, and a volume copies cheaply, since its copies share them.
class NavVolume3D final {
  public:
    // How a volume bakes: the side of its smallest voxel and the radius of its agent, in meters, and the part of the world it fills, the bounds of the geometry by default.
    struct Settings {
        float cellSize = 0.5F;
        float agentRadius = 0.5F;
        std::optional<math::Box3D> bounds{};

        // The most voxels a volume holds on its longest side.
        static constexpr std::size_t kMaxSideCells = std::size_t{1} << 14U;

        // Throws `std::invalid_argument` with a sentence that names the setting for a value that is not finite or out of its range.
        void validate() const;

        friend bool operator==(const Settings&, const Settings&) = default;
    };

    // Where a query searches and what it may cross. A point within `searchExtents` of open space, half the size of a box around it, snaps to the closest open point. A search visits at most `maxNodes` cells and answers with the partial path it found once it runs out. A smooth path drops every corner that a straight line can skip without crossing closed space or an area that costs more than the corners it skips.
    struct QueryOptions {
        const NavQueryFilter3D* filter = nullptr;
        math::Vec3 searchExtents{2.0F, 2.0F, 2.0F};
        std::size_t maxNodes = 65536;
        bool smooth = true;

        // Throws `std::invalid_argument` for search extents that are negative or not finite and for a search of no cells.
        void validate() const;
    };

    // A point of open space and its area.
    struct Location {
        math::Vec3 position;
        std::uint8_t area = 0;
    };

    // The path from the start to the goal, turning only at its corners. A `Partial` path ends at the open point closest to the goal that the start reaches, because the goal is cut off or the search ran out, and an `Outside` path has no points, because the start or the goal is not within the search extents of open space.
    struct Path {
        enum class Status : std::uint8_t {
            Complete,
            Partial,
            Outside,
        };

        std::vector<math::Vec3> points;
        Status status = Status::Complete;
        float length = 0.0F;
    };

    // An open cell, such as to draw the volume.
    struct Cell {
        math::Box3D box;
        std::uint8_t area = 0;
    };

    using BuildCallback = std::function<void(core::Result<NavVolume3D>)>;
    using PathCallback = std::function<void(core::Result<Path>)>;

    static constexpr std::string_view kOpen = "open";
    static constexpr std::uint8_t kOpenArea = 1;

    // Bakes the geometry with the settings, on the calling thread or, with a job system, with the parts of the space side by side on the task pool. Throws `std::invalid_argument` for settings out of their range, for a volume without bounds or with more voxels on a side than `Settings::kMaxSideCells`, and past the areas a volume holds.
    [[nodiscard]] static NavVolume3D build(const SourceGeometry3D& source, const Settings& settings, core::JobSystem* jobs = nullptr);

    // Bakes on the task pool, with the parts of the space side by side, and calls back on the frame thread with the volume or the error. The end of the owner cancels the bake and drops the call. Settings out of their range throw at once.
    static void buildAsync(core::JobSystem& jobs, std::shared_ptr<const SourceGeometry3D> source, const Settings& settings, BuildCallback callback, core::Lifetime owner = {});

    [[nodiscard]] const Settings& getSettings() const noexcept;

    // The box the voxels fill, which holds the bounds of the settings.
    [[nodiscard]] const math::Box3D& getBounds() const noexcept;
    [[nodiscard]] std::size_t getCellCount() const noexcept;

    // The names of the areas from area 1 on, where `open` comes first, and the area of a name. Throws `std::invalid_argument` for a name that the volume does not hold.
    [[nodiscard]] const std::vector<std::string>& getAreas() const noexcept;
    [[nodiscard]] std::uint8_t getArea(std::string_view name) const;

    // Returns the point itself when it lies in open space that the filter passes, or the closest such point within the search extents, or nothing.
    [[nodiscard]] std::optional<Location> findNearest(math::Vec3 point, const QueryOptions& options = kDefaultQuery) const;

    // Searches a path with a search of its own, which allocates. A `VolumeSearch3D` keeps its buffers between searches.
    [[nodiscard]] Path findPath(math::Vec3 start, math::Vec3 goal, const QueryOptions& options = kDefaultQuery) const;

    // Searches a path on the task pool and calls back on the frame thread, so a long search never holds a frame. The search reads a copy of the filter of the options, and the end of the owner cancels it and drops the call.
    void findPathAsync(core::JobSystem& jobs, math::Vec3 start, math::Vec3 goal, const QueryOptions& options, PathCallback callback, core::Lifetime owner = {}) const;

    // Casts a straight line from the start toward the end and returns nothing when it reaches the end, or where it met closed space or an area that the filter excludes, with the normal of the face it met. A start on a face belongs to the open space that it touches, so a line from there into closed space is a hit at the start with the normal of that face. A start outside open space that the filter passes is a hit at the start without a normal.
    [[nodiscard]] std::optional<math::RayHit3D> raycast(math::Vec3 start, math::Vec3 end, const QueryOptions& options = kDefaultQuery) const;

    [[nodiscard]] std::vector<Cell> getCells() const;

    // Draws the box the voxels fill with a label of the radius of the agent and the count of cells above it, and the edges of every open cell in the color of its area, faint for the area `open`, in meters through a debug drawing of a view of 3D.
    void debugDraw(const debug::DebugDrawClient& target) const;

    // The options of a query that names none.
    static const QueryOptions kDefaultQuery;

  private:
    struct State;

    explicit NavVolume3D(std::shared_ptr<const State> value) noexcept;

    friend class VolumeBaker3D;
    friend class VolumeSearch3D;

    std::shared_ptr<const State> state;
};

} // namespace haylen::navigation3d

namespace haylen::core {

template <> struct EnumNames<navigation3d::NavVolume3D::Path::Status> : EnumTable<navigation3d::NavVolume3D::Path::Status> {
    static constexpr std::array<Entry, 3> kNames{{{"complete", Value::Complete}, {"partial", Value::Partial}, {"outside", Value::Outside}}};
};

} // namespace haylen::core
