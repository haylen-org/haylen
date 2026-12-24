#pragma once

#include <DetourNavMesh.h>
#include <DetourNavMeshQuery.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "3d/navigation/recast/MeshLink3D.hpp"
#include "3d/navigation/recast/NavMeshFile3D.hpp"
#include "3d/navigation/recast/RandomPoints3D.hpp"
#include "3d/navigation/recast/TileAssembler3D.hpp"
#include "3d/navigation/recast/TileGrid3D.hpp"
#include "3d/navigation/recast/TileIndex3D.hpp"
#include "3d/navigation/recast/TileLayer3D.hpp"
#include "3d/navigation/recast/TileMesh3D.hpp"
#include "haylen/3d/navigation/Backend3D.hpp"
#include "haylen/3d/navigation/NavMesh3D.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Result.hpp"

namespace haylen::navigation3d::recast {

// What a navigation mesh owns: its settings and grid, the stored tiles of every column with the tiles of Detour made from them, its links and obstacles, the columns that wait for a rebuild and the query of the frame thread.
struct NavMeshState3D {
    // A column of the grid: what it stores, the tiles of Detour in place, the geometry of a bake that waits for it, and whether it waits for a rebuild or one runs.
    struct Column {
        std::vector<TileMesh3D> meshes;
        std::vector<TileLayer3D> layers;
        std::vector<dtTileRef> tiles;
        std::shared_ptr<const SourceGeometry3D> source;
        bool dirty = false;
        bool building = false;
    };

    // What the rebuild of a column reads, copied so it runs on a worker while the mesh changes.
    struct Work {
        int x = 0;
        int z = 0;
        std::shared_ptr<const SourceGeometry3D> source;
        std::vector<TileMesh3D> meshes;
        std::vector<TileLayer3D> layers;
        std::vector<MeshLink3D> links;
        std::vector<NavObstacle3D> obstacles;
    };

    // What the rebuild of a column made: the stored tiles of a new bake, and the tiles of Detour.
    struct Built {
        bool baked = false;
        std::vector<TileMesh3D> meshes;
        std::vector<TileLayer3D> layers;
        std::vector<TileAssembler3D::Tile> tiles;
    };

    // Who hears once the mesh is up to date, until its owner ends.
    struct Waiter {
        std::function<void(core::Result<void>)> callback;
        core::Lifetime owner;
    };

    // The bake that every column shares: the first job indexes the geometry and posts a job for each column, and the job of the last column to finish makes the mesh.
    struct Bake {
        core::JobSystem* jobs = nullptr;
        std::shared_ptr<const SourceGeometry3D> source;
        std::unique_ptr<NavMeshState3D> state;
        std::unique_ptr<TileIndex3D> index;
        std::atomic<std::size_t> remaining{0};
        std::mutex mutex;
        std::optional<core::Failure> failure;
        navigation3d::Backend3D::BakeCallback callback;
        core::Lifetime owner;
    };

    static constexpr std::size_t kLayerHeadroom = 4;
    static constexpr std::size_t kMaxQueryNodes = 65534;

    NavMeshSettings3D settings;
    TileGrid3D grid;
    std::vector<std::string> areas;
    std::unique_ptr<dtNavMesh, decltype(&dtFreeNavMesh)> mesh{nullptr, &dtFreeNavMesh};
    std::unique_ptr<dtNavMeshQuery, decltype(&dtFreeNavMeshQuery)> query{nullptr, &dtFreeNavMeshQuery};
    std::size_t queryNodes = 0;
    std::vector<Column> columns;
    std::map<std::uint32_t, MeshLink3D> links;
    std::uint32_t nextLink = 1;
    std::map<std::uint32_t, NavObstacle3D> obstacles;
    std::uint32_t nextObstacle = 1;
    std::size_t pending = 0;
    std::vector<Waiter> waiters;
    std::vector<std::size_t> dirtyColumns;

    // The buffers of the queries of the frame thread, which grow to the largest query and then stay.
    std::vector<dtPolyRef> polygons;
    std::vector<float> points;
    std::vector<unsigned char> pointFlags;
    std::vector<dtPolyRef> pointPolygons;

    RandomPoints3D::Buffers randomBuffers;

    // Bakes every column of the geometry, one after the other or in jobs, and makes the mesh from what they made.
    [[nodiscard]] static std::unique_ptr<NavMeshState3D> bake(const SourceGeometry3D& source, const NavMeshSettings3D& settings);
    static void bakeAsync(core::JobSystem& jobs, std::shared_ptr<const SourceGeometry3D> source, const NavMeshSettings3D& settings, navigation3d::Backend3D::BakeCallback callback, core::Lifetime owner);
    static void indexBake(const std::shared_ptr<Bake>& bake);
    static void bakeColumn(const std::shared_ptr<Bake>& bake, std::size_t index);
    static void deliverBake(const std::shared_ptr<Bake>& bake);
    [[nodiscard]] static std::unique_ptr<NavMeshState3D> make(const NavMeshFile3D::Contents& contents);
    [[nodiscard]] static Built buildColumn(const NavMeshSettings3D& settings, const TileGrid3D& grid, Work work);

    [[nodiscard]] NavMeshFile3D::Contents getContents() const;
    [[nodiscard]] std::uint8_t getArea(std::string_view name) const;
    void addSourceLinks(const SourceGeometry3D& source);
    [[nodiscard]] std::vector<MeshLink3D> collectLinks(int x, int z) const;
    [[nodiscard]] std::vector<NavObstacle3D> collectObstacles(int x, int z) const;

    // Starts Detour with room for the tiles the columns store and the layers that rebuilds may add.
    void start();
    void place(std::size_t column, Built built);
    [[nodiscard]] Work prepare(std::size_t column);
    void notify(const core::Result<void>& result);
    void finish(std::size_t column, core::Result<Built> result);
    void markColumns(const math::Box3D& area, const std::shared_ptr<const SourceGeometry3D>& source = {});
    void markColumn(std::size_t index);
    void markLinkColumn(const NavLink3D& link);
    [[nodiscard]] math::Box3D getObstacleBounds(const NavObstacle3D& obstacle) const noexcept;
    [[nodiscard]] dtNavMeshQuery& getQuery(std::size_t maxNodes);

    // The location of a point on a polygon, with the area of the polygon.
    [[nodiscard]] NavMesh3D::Location locate(dtPolyRef polygon, const std::array<float, 3>& position) const;
};

} // namespace haylen::navigation3d::recast
