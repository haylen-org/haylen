#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#include "2d/navigation/delaunay/MeshLink2D.hpp"
#include "2d/navigation/delaunay/NavGraph2D.hpp"
#include "2d/navigation/delaunay/NavMeshFile2D.hpp"
#include "2d/navigation/delaunay/NavMeshQuery2D.hpp"
#include "2d/navigation/delaunay/NavTile2D.hpp"
#include "2d/navigation/delaunay/TileGrid2D.hpp"
#include "haylen/2d/navigation/Backend2D.hpp"
#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Result.hpp"

namespace haylen::navigation2d::delaunay {

// What a navigation mesh of 2D owns: its settings and grid, the clipped polygons and the triangles of every tile, its links and obstacles, the tiles that wait for a rebuild, the graph that its queries walk, which is made again once a tile or a link changed, and the buffers of the queries of the frame thread.
struct NavMeshState2D {
    // A tile: its clipped polygons, the geometry of a build that waits for it with the areas of that geometry in the mesh, whether obstacles cut the triangles in place, which a file leaves out, and whether it waits for a rebuild or one runs.
    struct Tile {
        std::vector<NavTile2D::Polygon> sources;
        std::shared_ptr<const SourceGeometry2D> source;
        std::vector<std::uint8_t> sourceAreas;
        bool carved = false;
        bool dirty = false;
        bool building = false;
    };

    // What the rebuild of a tile reads, copied so it runs on a worker while the mesh changes.
    struct Work {
        math::Vec2 min;
        math::Vec2 max;
        std::shared_ptr<const SourceGeometry2D> source;
        std::vector<std::uint8_t> sourceAreas;
        std::vector<NavTile2D::Polygon> sources;
        std::vector<std::vector<math::Vec2>> obstacles;
    };

    struct Built {
        std::vector<NavTile2D::Polygon> sources;
        NavTile2D::Mesh mesh;
        bool carved = false;
    };

    // Who hears once the mesh is up to date, until its owner ends.
    struct Waiter {
        std::function<void(core::Result<void>)> callback;
        core::Lifetime owner;
    };

    // The build that every tile shares, whose last tile to finish makes the mesh.
    struct Bake {
        core::JobSystem* jobs = nullptr;
        std::shared_ptr<const SourceGeometry2D> source;
        std::unique_ptr<NavMeshState2D> state;
        std::atomic<std::size_t> remaining{0};
        std::mutex mutex;
        std::optional<core::Failure> failure;
        navigation2d::Backend2D::BakeCallback callback;
        core::Lifetime owner;
    };

    NavMeshSettings2D settings;
    TileGrid2D grid;
    std::vector<std::string> areas;
    std::vector<Tile> tiles;
    std::vector<NavTile2D::Mesh> meshes;
    std::map<std::uint32_t, MeshLink2D> links;
    std::uint32_t nextLink = 1;
    std::map<std::uint32_t, NavObstacle2D> obstacles;
    std::uint32_t nextObstacle = 1;
    std::size_t pending = 0;
    bool linksChanged = false;
    bool stale = true;
    std::vector<Waiter> waiters;
    std::vector<std::size_t> dirtyTiles;
    NavGraph2D graph;

    // Grows each time the graph is made again.
    std::uint64_t graphVersion = 0;
    NavMeshQuery2D query;

    [[nodiscard]] static std::unique_ptr<NavMeshState2D> bake(const SourceGeometry2D& source, const NavMeshSettings2D& settings);
    static void bakeAsync(core::JobSystem& jobs, std::shared_ptr<const SourceGeometry2D> source, const NavMeshSettings2D& settings, navigation2d::Backend2D::BakeCallback callback, core::Lifetime owner);
    static void bakeTile(const std::shared_ptr<Bake>& bake, std::size_t index);
    static void deliverBake(const std::shared_ptr<Bake>& bake);
    [[nodiscard]] static std::unique_ptr<NavMeshState2D> start(const SourceGeometry2D& source, const NavMeshSettings2D& settings);
    [[nodiscard]] static std::unique_ptr<NavMeshState2D> make(NavMeshFile2D::Contents contents);
    [[nodiscard]] static Built buildTile(Work work);

    // The outline that an obstacle carves, where a circle becomes a polygon whose sides touch the circle.
    [[nodiscard]] static std::vector<math::Vec2> getOutline(const NavObstacle2D& obstacle);

    [[nodiscard]] NavMeshFile2D::Contents getContents() const;
    [[nodiscard]] std::uint8_t getArea(std::string_view name) const;

    // The area in the mesh of every area of the geometry, by its number in the geometry.
    [[nodiscard]] std::vector<std::uint8_t> mapAreas(const SourceGeometry2D& source) const;
    void addSourceLinks(const SourceGeometry2D& source);
    [[nodiscard]] std::vector<std::vector<math::Vec2>> collectObstacles(std::size_t tile) const;

    // The graph of the tiles in place, made again when a tile or a link changed since the last query.
    [[nodiscard]] const NavGraph2D& getGraph();

    void place(std::size_t tile, Built built);
    [[nodiscard]] Work prepare(std::size_t tile);
    void finish(std::size_t tile, core::Result<Built> result);
    void notify(const core::Result<void>& result);
    void markTiles(const math::Rect2D& area, const std::shared_ptr<const SourceGeometry2D>& source = {});
    void markTile(std::size_t tile);
};

} // namespace haylen::navigation2d::delaunay
