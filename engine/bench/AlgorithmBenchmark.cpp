#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "2d/navigation/delaunay/Backend2D.hpp"
#include "2d/physics/box2d/Backend2D.hpp"
#include "3d/graphics/LightClusters3D.hpp"
#include "3d/navigation/recast/Backend3D.hpp"
#include "haylen/2d/navigation/Avoidance2D.hpp"
#include "haylen/2d/navigation/Crowd2D.hpp"
#include "haylen/2d/navigation/FlowField.hpp"
#include "haylen/2d/navigation/Grid.hpp"
#include "haylen/2d/navigation/GridSearch.hpp"
#include "haylen/2d/navigation/HierarchicalPathfinder.hpp"
#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/2d/navigation/NavMeshSettings2D.hpp"
#include "haylen/2d/navigation/NavObstacle2D.hpp"
#include "haylen/2d/navigation/SourceGeometry2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/RayBatch2D.hpp"
#include "haylen/2d/physics/World2D.hpp"
#include "haylen/2d/spatial/AabbTree2D.hpp"
#include "haylen/2d/spatial/KdTree2D.hpp"
#include "haylen/2d/spatial/SpatialRayHit2D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/navigation/Crowd3D.hpp"
#include "haylen/3d/navigation/NavMesh3D.hpp"
#include "haylen/3d/navigation/NavVolume3D.hpp"
#include "haylen/3d/navigation/VolumeSearch3D.hpp"
#include "haylen/3d/spatial/AabbTree3D.hpp"
#include "haylen/3d/spatial/Bvh.hpp"
#include "haylen/3d/spatial/HashGrid3D.hpp"
#include "haylen/3d/spatial/KdTree3D.hpp"
#include "haylen/3d/spatial/MeshBvh.hpp"
#include "haylen/3d/spatial/Octree.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Geometry3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/MatrixBatch.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Ray2D.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/spatial/Neighbor.hpp"
#include "support/BenchmarkProgram.hpp"
#include "support/BenchmarkTable.hpp"

namespace haylen::bench {

// Times the path finding and crowds of 2D and 3D, the spatial structures of 2D and 3D, mesh hierarchy, the light clusters of 3D, ray casting and batch math algorithms on the CPU and prints the average time of each run.
class AlgorithmBenchmark final {
  public:
    static int run() {
        core::JobSystem jobs([](const std::string& message) { std::fprintf(stderr, "%s\n", message.c_str()); });
        BenchmarkTable::printTitles("Algorithm");

        measureGridPaths();
        measureNavMesh(jobs);
        measureAvoidance(jobs);
        measureNavigation3D(jobs);
        measureSpatial();
        measureSpatial3D();
        measureMeshBvh();
        measureLightClusters3D();
        measureRaycasts(jobs);
        measureBatchMath();
        return 0;
    }

  private:
    static constexpr int kGridSize = 512;
    static constexpr int kPathPairs = 100;

    // Fills a grid with random walls, keeping every chosen start and goal open so each pair has a real search to do.
    [[nodiscard]] static navigation2d::Grid mazeGrid(float wallChance, std::vector<std::pair<navigation2d::Grid::Cell, navigation2d::Grid::Cell>>& pairs) {
        navigation2d::Grid grid(kGridSize, kGridSize);
        math::Random random(11);
        for (int y = 0; y < kGridSize; ++y) {
            for (int x = 0; x < kGridSize; ++x) {
                grid.setWalkable({x, y}, !random.chance(wallChance));
            }
        }

        for (int pair = 0; pair < kPathPairs; ++pair) {
            const navigation2d::Grid::Cell start{random.range(0, 63), random.range(0, kGridSize - 1)};
            const navigation2d::Grid::Cell goal{random.range(kGridSize - 64, kGridSize - 1), random.range(0, kGridSize - 1)};
            grid.setWalkable(start, true);
            grid.setWalkable(goal, true);
            pairs.emplace_back(start, goal);
        }

        return grid;
    }

    static void measureGridPaths() {
        std::vector<std::pair<navigation2d::Grid::Cell, navigation2d::Grid::Cell>> sparsePairs;
        const navigation2d::Grid sparse = mazeGrid(0.05F, sparsePairs);
        std::vector<std::pair<navigation2d::Grid::Cell, navigation2d::Grid::Cell>> pairs;
        const navigation2d::Grid grid = mazeGrid(0.25F, pairs);
        navigation2d::GridSearch search;
        // clang-format off
        BenchmarkTable::measure("A* 512x512, 5% walls, one path across", kPathPairs, [&, pair = std::size_t{0}]() mutable {
            (void)search.findPath(sparse, sparsePairs[pair].first, sparsePairs[pair].second);
            pair = (pair + 1) % sparsePairs.size();
        });
        BenchmarkTable::measure("Jump point search 512x512, 5% walls", kPathPairs, [&, pair = std::size_t{0}]() mutable {
            (void)search.findPath(sparse, sparsePairs[pair].first, sparsePairs[pair].second, {.jumpPoint = true});
            pair = (pair + 1) % sparsePairs.size();
        });
        BenchmarkTable::measure("A* 512x512, 25% walls, one path across", kPathPairs, [&, pair = std::size_t{0}]() mutable {
            (void)search.findPath(grid, pairs[pair].first, pairs[pair].second);
            pair = (pair + 1) % pairs.size();
        });
        BenchmarkTable::measure("Weighted A* 512x512, weight 2", kPathPairs, [&, pair = std::size_t{0}]() mutable {
            (void)search.findPath(grid, pairs[pair].first, pairs[pair].second, {.weight = 2.0F});
            pair = (pair + 1) % pairs.size();
        });
        BenchmarkTable::measure("Jump point search 512x512, one path across", kPathPairs, [&, pair = std::size_t{0}]() mutable {
            (void)search.findPath(grid, pairs[pair].first, pairs[pair].second, {.jumpPoint = true});
            pair = (pair + 1) % pairs.size();
        });
        BenchmarkTable::measure("Flow field 512x512, 4 goals", 10, [&grid, &pairs] {
            navigation2d::FlowField field;
            field.compute(grid, std::vector<navigation2d::Grid::Cell>{pairs.front().second, {0, 0}, {511, 511}, {256, 256}});
        });
        // clang-format on

        BenchmarkTable::measure("HPA* build 512x512, clusters of 16", 3, [&grid] { navigation2d::HierarchicalPathfinder hierarchy(grid, {.clusterSize = 16}); });
        navigation2d::HierarchicalPathfinder hierarchy(grid, {.clusterSize = 16});
        // clang-format off
        BenchmarkTable::measure("HPA* 512x512, one path across", kPathPairs, [&, pair = std::size_t{0}]() mutable {
            (void)hierarchy.findPath(grid, pairs[pair].first, pairs[pair].second);
            pair = (pair + 1) % pairs.size();
        });
        // clang-format on
    }

    // Returns a floor of 4096 by 4096 units with 400 square holes.
    [[nodiscard]] static navigation2d::SourceGeometry2D obstacleYard(math::Random& random) {
        navigation2d::SourceGeometry2D source;
        source.addBox({2048.0F, 2048.0F}, {2048.0F, 2048.0F});
        for (int obstacle = 0; obstacle < 400; ++obstacle) {
            const math::Vec2 center{random.range(100.0F, 3996.0F), random.range(100.0F, 3996.0F)};
            const float size = random.range(10.0F, 60.0F);
            source.addBox(center, {size, size}, 0.0F, navigation2d::SourceGeometry2D::kNone);
        }

        return source;
    }

    static void measureNavMesh(core::JobSystem& jobs) {
        math::Random random(12);
        const navigation2d::SourceGeometry2D yard = obstacleYard(random);
        const navigation2d::NavMeshSettings2D settings;
        const navigation2d::delaunay::Backend2D backend;
        BenchmarkTable::measure("Navmesh build 4096x4096, 400 obstacles", 5, [&] { (void)navigation2d::NavMesh2D::build(backend, yard, settings); });
        navigation2d::NavMesh2D mesh = navigation2d::NavMesh2D::build(backend, yard, settings);
        const std::vector<std::uint8_t> file = mesh.encode();
        BenchmarkTable::measure("Navmesh read 4096x4096, 400 obstacles", 20, [&backend, &file] { (void)navigation2d::NavMesh2D::decode(backend, file, "yard.navmesh2d"); });

        std::vector<std::pair<math::Vec2, math::Vec2>> trips;
        while (trips.size() < 200) {
            const std::optional<navigation2d::NavMesh2D::Location> start = mesh.findRandomPoint(random);
            const std::optional<navigation2d::NavMesh2D::Location> goal = mesh.findRandomPoint(random);
            if (start && goal) {
                trips.emplace_back(start->position, goal->position);
            }
        }

        // clang-format off
        BenchmarkTable::measure("Navmesh path with the funnel, radius 8", 1000, [&, trip = std::size_t{0}]() mutable {
            (void)mesh.findPath(trips[trip].first, trips[trip].second, {.radius = 8.0F});
            trip = (trip + 1) % trips.size();
        });
        // clang-format on

        navigation2d::Crowd2D crowd(mesh, {.maxAgents = 2000, .maxAgentRadius = 8.0F});
        for (const auto& [start, goal] : trips) {
            for (int agent = 0; agent < 10; ++agent) {
                const navigation2d::Crowd2D::AgentId id = crowd.addAgent({.position = start, .radius = 8.0F});
                crowd.setTarget(id, goal);
            }
        }
        for (int step = 0; step < 30; ++step) {
            crowd.step(1.0F / 30.0F, &jobs);
        }
        BenchmarkTable::measure("Navmesh crowd step, 2000 agents, one thread", 20, [&crowd] { crowd.step(1.0F / 60.0F); });
        BenchmarkTable::measure("Navmesh crowd step, 2000 agents, job system", 20, [&crowd, &jobs] { crowd.step(1.0F / 60.0F, &jobs); });

        // A crate that moves rebuilds the tiles around it.
        const std::uint32_t crate = mesh.addObstacle(navigation2d::NavObstacle2D::box({2048.0F, 2048.0F}, {24.0F, 24.0F}));
        mesh.update(nullptr);
        // clang-format off
        BenchmarkTable::measure("Navmesh obstacle move, tiles rebuilt", 50, [&, step = 0]() mutable {
            mesh.setObstacle(crate, navigation2d::NavObstacle2D::box({2048.0F + static_cast<float>(step % 64) * 8.0F, 2048.0F}, {24.0F, 24.0F}));
            mesh.update(nullptr);
            ++step;
        });
        // clang-format on
    }

    static void measureAvoidance(core::JobSystem& jobs) {
        navigation2d::Avoidance2D avoidance;
        math::Random random(13);
        for (int agent = 0; agent < 2000; ++agent) {
            const math::Vec2 position{random.range(0.0F, 3000.0F), random.range(0.0F, 3000.0F)};
            const navigation2d::Avoidance2D::AgentId id = avoidance.addAgent({.position = position, .radius = 8.0F, .maxSpeed = 80.0F, .neighborDistance = 60.0F});
            avoidance.setTarget(id, {3000.0F - position.x, 3000.0F - position.y});
        }

        BenchmarkTable::measure("Avoidance step, 2000 ORCA agents, one thread", 20, [&avoidance] { avoidance.step(1.0F / 60.0F); });
        BenchmarkTable::measure("Avoidance step, 2000 ORCA agents, job system", 20, [&avoidance, &jobs] { avoidance.step(1.0F / 60.0F, &jobs); });

        // Navmesh builds keep every worker busy, like a level that builds its mesh in the background while its agents walk.
        const auto yard = std::make_shared<const navigation2d::SourceGeometry2D>(obstacleYard(random));
        std::atomic<std::size_t> building = jobs.getWorkerCount() * 4;
        for (std::size_t build = building; build > 0; --build) {
            // clang-format off
            jobs.schedule([yard, &building] {
                const navigation2d::delaunay::Backend2D backend;
                (void)navigation2d::NavMesh2D::build(backend, *yard, navigation2d::NavMeshSettings2D{});
                --building;
            });
            // clang-format on
        }

        BenchmarkTable::measureCold("Avoidance step, 2000 ORCA agents, pool busy building", 20, [&avoidance, &jobs] { avoidance.step(1.0F / 60.0F, &jobs); });

        while (building > 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }

    // Returns a world of 200 by 200 meters with 300 boxes of crates and walls on its floor.
    [[nodiscard]] static navigation3d::SourceGeometry3D crateYard(math::Random& random) {
        navigation3d::SourceGeometry3D source;
        const std::vector<math::Vec3> corners{{-100.0F, 0.0F, -100.0F}, {-100.0F, 0.0F, 100.0F}, {100.0F, 0.0F, 100.0F}, {100.0F, 0.0F, -100.0F}};
        const std::vector<std::uint32_t> indices{0, 1, 2, 0, 2, 3};
        source.addMesh(corners, indices);
        for (int crate = 0; crate < 300; ++crate) {
            const math::Vec3 center{random.range(-95.0F, 95.0F), 1.0F, random.range(-95.0F, 95.0F)};
            const math::Vec3 half{random.range(0.5F, 3.0F), 1.0F, random.range(0.5F, 3.0F)};
            source.addBox({.center = center, .rotation = math::Quat::fromAxisAngle(math::Vec3::up(), random.range(0.0F, 3.0F)), .halfExtents = half});
        }

        return source;
    }

    static void measureNavigation3D(core::JobSystem& jobs) {
        math::Random random(14);
        const navigation3d::SourceGeometry3D yard = crateYard(random);
        navigation3d::NavMeshSettings3D settings;
        settings.agentRadius = 0.4F;
        const navigation3d::recast::Backend3D backend;
        BenchmarkTable::measureCold("3D navmesh bake 200x200 m, 300 boxes, one thread", 3, [&] { (void)navigation3d::NavMesh3D::build(backend, yard, settings); });
        const navigation3d::NavMesh3D mesh = navigation3d::NavMesh3D::build(backend, yard, settings);

        std::vector<std::pair<math::Vec3, math::Vec3>> trips;
        while (trips.size() < 200) {
            const std::optional<navigation3d::NavMesh3D::Location> start = mesh.findRandomPoint(random);
            const std::optional<navigation3d::NavMesh3D::Location> goal = mesh.findRandomPoint(random);
            if (start && goal) {
                trips.emplace_back(start->position, goal->position);
            }
        }

        // clang-format off
        BenchmarkTable::measure("3D navmesh path with the funnel across the yard", 1000, [&, trip = std::size_t{0}]() mutable {
            (void)mesh.findPath(trips[trip].first, trips[trip].second);
            trip = (trip + 1) % trips.size();
        });
        // clang-format on

        navigation3d::Crowd3D crowd(mesh, {.maxAgents = 2000, .maxAgentRadius = 0.4F});
        for (const auto& [start, goal] : trips) {
            for (int agent = 0; agent < 10; ++agent) {
                const navigation3d::Crowd3D::AgentId id = crowd.addAgent({.position = start, .radius = 0.4F});
                crowd.setTarget(id, goal);
            }
        }
        for (int step = 0; step < 30; ++step) {
            crowd.step(1.0F / 30.0F, &jobs);
        }
        BenchmarkTable::measure("3D crowd step, 2000 agents, one thread", 20, [&crowd] { crowd.step(1.0F / 60.0F); });
        BenchmarkTable::measure("3D crowd step, 2000 agents, job system", 20, [&crowd, &jobs] { crowd.step(1.0F / 60.0F, &jobs); });

        // A crate that moves rebuilds the tiles around it from their layers.
        settings.obstacles = true;
        navigation3d::NavMesh3D carved = navigation3d::NavMesh3D::build(backend, yard, settings);
        const std::uint32_t crate = carved.addObstacle(navigation3d::NavObstacle3D::box({0.0F, 1.0F, 0.0F}, {1.0F, 1.0F, 1.0F}));
        carved.update(nullptr);
        // clang-format off
        BenchmarkTable::measure("3D navmesh obstacle move, tiles rebuilt", 50, [&carved, crate, x = 0.0F]() mutable {
            x = x > 40.0F ? -40.0F : x + 0.5F;
            carved.setObstacle(crate, navigation3d::NavObstacle3D::box({x, 1.0F, 0.0F}, {1.0F, 1.0F, 1.0F}));
            carved.update(nullptr);
        });
        // clang-format on

        measureNavigationVolume(jobs, random);
    }

    // The yard with towers of 30 meters among its crates, as the open space of 40 meters over it that drones fly through.
    static void measureNavigationVolume(core::JobSystem& jobs, math::Random& random) {
        navigation3d::SourceGeometry3D towers = crateYard(random);
        for (int tower = 0; tower < 40; ++tower) {
            const math::Vec3 center{random.range(-90.0F, 90.0F), 15.0F, random.range(-90.0F, 90.0F)};
            towers.addBox({.center = center, .rotation = math::Quat::identity(), .halfExtents = {random.range(2.0F, 6.0F), 15.0F, random.range(2.0F, 6.0F)}});
        }
        const navigation3d::NavVolume3D::Settings settings{.cellSize = 0.5F, .agentRadius = 0.5F, .bounds = math::Box3D{{-100.0F, 0.0F, -100.0F}, {100.0F, 40.0F, 100.0F}}};
        BenchmarkTable::measureCold("3D volume bake 200x40x200 m, one thread", 3, [&] { (void)navigation3d::NavVolume3D::build(towers, settings); });
        BenchmarkTable::measureCold("3D volume bake 200x40x200 m, job system", 3, [&] { (void)navigation3d::NavVolume3D::build(towers, settings, &jobs); });

        const navigation3d::NavVolume3D volume = navigation3d::NavVolume3D::build(towers, settings, &jobs);
        std::vector<std::pair<math::Vec3, math::Vec3>> flights;
        for (int flight = 0; flight < 100; ++flight) {
            flights.emplace_back(math::Vec3{random.range(-95.0F, 95.0F), random.range(3.0F, 35.0F), -95.0F}, math::Vec3{random.range(-95.0F, 95.0F), random.range(3.0F, 35.0F), 95.0F});
        }

        navigation3d::VolumeSearch3D search;
        navigation3d::NavVolume3D::Path path;
        // clang-format off
        BenchmarkTable::measure("3D volume path across the towers", 200, [&, flight = std::size_t{0}]() mutable {
            search.findPath(volume, flights[flight].first, flights[flight].second, path);
            flight = (flight + 1) % flights.size();
        });
        // clang-format on
    }

    static void measureSpatial() {
        spatial2d::AabbTree2D tree;
        spatial2d::KdTree2D points;
        math::Random random(14);
        for (std::uint64_t id = 0; id < 100000; ++id) {
            const math::Vec2 position{random.range(0.0F, 10000.0F), random.range(0.0F, 10000.0F)};
            tree.set(id, {position.x, position.y, 8.0F, 8.0F});
            points.set(id, position);
        }

        points.build();
        std::vector<std::uint64_t> ids;
        std::vector<spatial::Neighbor> neighbors;
        std::vector<spatial2d::SpatialRayHit2D> hits;
        // clang-format off
        BenchmarkTable::measure("AABB tree, 1000 area queries in 100000 entries", 10, [&] {
            for (int query = 0; query < 1000; ++query) {
                tree.query({random.range(0.0F, 9900.0F), random.range(0.0F, 9900.0F), 100.0F, 100.0F}, ids);
            }
        });
        BenchmarkTable::measure("AABB tree, 1000 rays of 500 units", 10, [&] {
            for (int ray = 0; ray < 1000; ++ray) {
                const math::Vec2 start{random.range(0.0F, 10000.0F), random.range(0.0F, 10000.0F)};
                tree.raycast(math::Ray2D::fromAngle(start, random.range(0.0F, 6.28F), 500.0F), 1, hits);
            }
        });
        BenchmarkTable::measure("k-d tree, 1000 queries for the 8 nearest", 10, [&] {
            for (int query = 0; query < 1000; ++query) {
                points.nearest({random.range(0.0F, 10000.0F), random.range(0.0F, 10000.0F)}, 8, 1e9F, neighbors);
            }
        });
        // clang-format on
    }

    // The queries that every 3D structure answers on one scene, so their times compare with each other and with a search through every box.
    struct SpatialQueries {
        std::vector<math::Box3D> areas;
        std::vector<math::Frustum3D> frustums;
        std::vector<math::Ray3D> rays;
        std::vector<math::Vec3> points;
    };

    [[nodiscard]] static SpatialQueries spatialQueries(math::Random& random) {
        SpatialQueries queries;
        for (int query = 0; query < 1000; ++query) {
            const math::Vec3 place{random.range(-500.0F, 500.0F), random.range(-50.0F, 50.0F), random.range(-500.0F, 500.0F)};
            const math::Vec3 aim{random.range(-500.0F, 500.0F), 0.0F, random.range(-500.0F, 500.0F)};
            queries.areas.push_back(math::Box3D::fromCenter(place, {20.0F, 20.0F, 20.0F}));
            queries.rays.push_back(math::Ray3D::between(place, aim));
            queries.points.push_back(place);
            if (query < 100) {
                const math::Mat4 viewProjection = math::Mat4::perspective({.aspect = 16.0F / 9.0F, .nearPlane = 0.1F, .farPlane = 300.0F}) * math::Mat4::lookAt(place, aim);
                queries.frustums.push_back(math::Frustum3D::fromMatrix(viewProjection, math::Mat4::DepthRange::ZeroToOne));
            }
        }

        return queries;
    }

    template <typename Structure> static void measureStructure(const char* name, const Structure& structure, const SpatialQueries& queries) {
        std::vector<std::uint64_t> ids;
        std::vector<spatial3d::SpatialRayHit3D> hits;
        std::vector<spatial::Neighbor> neighbors;
        const std::string prefix = name;
        // clang-format off
        BenchmarkTable::measure((prefix + ", 1000 box queries").c_str(), 5, [&] {
            for (const math::Box3D& area : queries.areas) {
                structure.query(area, ids);
            }
        });
        BenchmarkTable::measure((prefix + ", 100 frustum queries").c_str(), 5, [&] {
            for (const math::Frustum3D& frustum : queries.frustums) {
                structure.queryFrustum(frustum, ids);
            }
        });
        BenchmarkTable::measure((prefix + ", 1000 rays for the first hit").c_str(), 5, [&] {
            for (const math::Ray3D& ray : queries.rays) {
                structure.raycast(ray, 1, hits);
            }
        });
        BenchmarkTable::measure((prefix + ", 1000 queries for the 8 nearest").c_str(), 5, [&] {
            for (const math::Vec3& point : queries.points) {
                structure.nearest(point, 8, 1e9F, neighbors);
            }
        });
        // clang-format on
    }

    // Measures every 3D structure over 100000 boxes of one to four meters in a kilometer, next to a search through every box.
    static void measureSpatial3D() {
        constexpr std::size_t kCount = 100000;
        math::Random random(31);
        std::vector<std::uint64_t> ids;
        std::vector<math::Box3D> boxes;
        std::vector<math::Sphere3D> spheres;
        for (std::size_t index = 0; index < kCount; ++index) {
            const math::Vec3 center{random.range(-500.0F, 500.0F), random.range(-50.0F, 50.0F), random.range(-500.0F, 500.0F)};
            const math::Vec3 size{random.range(1.0F, 4.0F), random.range(1.0F, 4.0F), random.range(1.0F, 4.0F)};
            ids.push_back(index);
            boxes.push_back(math::Box3D::fromCenter(center, size));
            spheres.push_back({center, size.x * 0.5F});
        }

        const SpatialQueries queries = spatialQueries(random);
        spatial3d::HashGrid3D grid(4.0F);
        spatial3d::Octree octree({{-512.0F, -64.0F, -512.0F}, {512.0F, 64.0F, 512.0F}}, {.maxEntries = 16, .maxDepth = 10});
        spatial3d::AabbTree3D tree;
        spatial3d::Bvh bvh;
        spatial3d::KdTree3D points;
        // clang-format off
        BenchmarkTable::measureCold("3D hash grid, set 100000 boxes", 1, [&] { grid.setAll(ids, boxes); });
        BenchmarkTable::measureCold("3D octree, set 100000 boxes", 1, [&] { octree.setAll(ids, boxes); });
        BenchmarkTable::measureCold("3D AABB tree, set 100000 boxes", 1, [&] { tree.setAll(ids, boxes); });
        BenchmarkTable::measureCold("BVH, set and build 100000 boxes", 1, [&] {
            bvh.setAll(ids, boxes);
            bvh.build();
        });
        BenchmarkTable::measure("BVH, refit 100000 boxes", 5, [&] { bvh.refit(); });
        BenchmarkTable::measureCold("3D k-d tree, set and build 100000 spheres", 1, [&] {
            points.setAll(ids, spheres);
            points.build();
        });
        // clang-format on

        measureStructure("3D hash grid", grid, queries);
        measureStructure("3D octree", octree, queries);
        measureStructure("3D AABB tree", tree, queries);
        measureStructure("BVH", bvh, queries);
        measureStructure("3D k-d tree", points, queries);

        std::size_t found = 0;
        // clang-format off
        BenchmarkTable::measure("Every box, 10 box queries", 3, [&] {
            for (std::size_t query = 0; query < 10; ++query) {
                found = static_cast<std::size_t>(std::ranges::count_if(boxes, [&](const math::Box3D& box) { return box.intersects(queries.areas[query]); }));
            }
        });
        // clang-format on
        std::printf("Boxes in the last area: %zu\n", found);
    }

    // Measures the rays and closest points of a mesh of 200000 triangles, next to a search through every triangle.
    // The clusters of a view of 1000 lamps that move in every frame, listed on the CPU as a device without compute lists them, and only planned, as a device with compute plans them before its dispatches list them, so the difference is the work that compute takes off the CPU.
    static void measureLightClusters3D() {
        graphics3d::Camera3D camera;
        camera.position = {0.0F, 6.0F, 8.0F};
        camera.lookAt({0.0F, 0.0F, -12.0F});
        const graphics3d::LightClusters3D::Frame frame{.view = camera.getViewMatrix(), .projection = camera.getProjectionMatrix({1920.0F, 1080.0F}, math::Mat4::DepthRange::ZeroToOne, true), .nearPlane = camera.nearPlane, .width = 1920, .height = 1080};
        std::array<std::vector<graphics3d::LightClusters3D::Light>, 2> frames;
        for (std::uint16_t index = 0; index < 1000; ++index) {
            const math::Vec3 place{static_cast<float>(index % 40) * 1.3F - 26.0F, 1.6F, -static_cast<float>(index / 40) * 1.3F + 4.0F};
            frames[0].push_back({.position = place, .range = 3.0F, .index = index});
            frames[1].push_back({.position = place + math::Vec3{0.0F, 0.1F, 0.0F}, .range = 3.0F, .index = index});
        }

        graphics3d::LightClusters3D built;
        graphics3d::LightClusters3D planned;
        // clang-format off
        BenchmarkTable::measure("Light clusters of 3D, 1000 moving lamps, listed on the CPU", 200, [&, turn = std::size_t{0}]() mutable {
            built.build(frame, frames[turn % 2]);
            ++turn;
        });
        BenchmarkTable::measure("Light clusters of 3D, 1000 moving lamps, planned for compute", 200, [&, turn = std::size_t{0}]() mutable {
            planned.plan(frame, frames[turn % 2]);
            ++turn;
        });
        // clang-format on
    }

    static void measureMeshBvh() {
        constexpr int kSide = 316;
        math::Random random(32);
        std::vector<float> positions;
        for (int z = 0; z <= kSide; ++z) {
            for (int x = 0; x <= kSide; ++x) {
                positions.insert(positions.end(), {static_cast<float>(x), random.range(-0.5F, 0.5F), static_cast<float>(-z)});
            }
        }

        std::vector<std::uint32_t> indices;
        for (int z = 0; z < kSide; ++z) {
            for (int x = 0; x < kSide; ++x) {
                const auto corner = static_cast<std::uint32_t>(z * (kSide + 1) + x);
                const auto row = static_cast<std::uint32_t>(kSide + 1);
                indices.insert(indices.end(), {corner, corner + 1, corner + row + 1, corner, corner + row + 1, corner + row});
            }
        }

        std::optional<spatial3d::MeshBvh> mesh;
        BenchmarkTable::measureCold("Mesh BVH, build 200000 triangles", 1, [&] { mesh.emplace(positions, indices); });
        const auto side = static_cast<float>(kSide);
        std::vector<math::Ray3D> rays;
        for (int ray = 0; ray < 10000; ++ray) {
            const math::Vec3 start{random.range(0.0F, side), 20.0F, random.range(-side, 0.0F)};
            const math::Vec3 end{random.range(0.0F, side), -1.0F, random.range(-side, 0.0F)};
            rays.push_back(math::Ray3D::between(start, end));
        }

        std::size_t hits = 0;
        // clang-format off
        BenchmarkTable::measure("Mesh BVH, 10000 rays", 5, [&] {
            hits = 0;
            for (const math::Ray3D& ray : rays) {
                hits += mesh->raycast(ray).has_value() ? std::size_t{1} : std::size_t{0};
            }
        });
        BenchmarkTable::measure("Mesh BVH, 10000 closest points", 5, [&] {
            for (const math::Ray3D& ray : rays) {
                (void)mesh->closestPoint(ray.origin);
            }
        });
        BenchmarkTable::measure("Every triangle, 10 rays", 3, [&] {
            for (std::size_t ray = 0; ray < 10; ++ray) {
                for (std::uint32_t triangle = 0; triangle < mesh->getTriangleCount(); ++triangle) {
                    (void)math::Geometry3D::raycast(rays[ray], mesh->getTriangle(triangle));
                }
            }
        });
        // clang-format on
        std::printf("Rays that hit the mesh: %zu of %zu\n", hits, rays.size());
    }

    static void measureRaycasts(core::JobSystem& jobs) {
        physics2d::box2d::Backend2D backend;
        physics2d::World2D alone({.gravity = {}}, backend);
        physics2d::World2D shared({.gravity = {}}, backend, &jobs);
        math::Random random(15);
        for (int box = 0; box < 2000; ++box) {
            const math::Vec2 position{random.range(0.0F, 4000.0F), random.range(0.0F, 4000.0F)};
            const math::Vec2 size{random.range(10.0F, 60.0F), random.range(10.0F, 60.0F)};
            const std::shared_ptr<const physics2d::CollisionShape2D> shape = physics2d::CollisionShape2D::make(physics2d::CollisionShape2D::Box{size});
            (void)alone.addBody({.type = physics2d::Body2D::Type::Static, .shape = shape, .position = position});
            (void)shared.addBody({.type = physics2d::Body2D::Type::Static, .shape = shape, .position = position});
        }

        physics2d::RayBatch2D batch;
        batch.resize(100000);
        for (std::size_t ray = 0; ray < batch.size(); ++ray) {
            const math::Vec2 start{random.range(0.0F, 4000.0F), random.range(0.0F, 4000.0F)};
            batch.setRay(ray, math::Ray2D::fromAngle(start, random.range(0.0F, 6.28F), 400.0F));
        }

        BenchmarkTable::measure("Physics batch of 100000 rays, one thread", 5, [&] { alone.raycastBatch(batch); });
        BenchmarkTable::measure("Physics batch of 100000 rays, job system", 5, [&] { shared.raycastBatch(batch); });
        std::printf("Job system workers: %zu, hardware threads: %u\n", jobs.getWorkerCount(), std::thread::hardware_concurrency());
    }

    // Compares the batches of matrices, points and culling with the same work done one value at a time by the scalar math of `Mat4` and `Frustum3D`.
    static void measureBatchMath() {
        constexpr std::size_t kCount = 100000;
        math::Random random(23);
        std::vector<math::Mat4> matrices;
        std::vector<math::Vec3> points;
        std::vector<math::Box3D> boxes;
        for (std::size_t index = 0; index < kCount; ++index) {
            const math::Vec3 position{random.range(-500.0F, 500.0F), random.range(-50.0F, 50.0F), random.range(-500.0F, 500.0F)};
            matrices.push_back(math::Mat4::compose(position, math::Quat::fromAxisAngle(math::Vec3::up(), random.range(0.0F, 6.28F)), {1.0F, 1.0F, 1.0F}));
            points.push_back(position);
            boxes.push_back(math::Box3D::fromCenter(position, {random.range(0.5F, 8.0F), random.range(0.5F, 8.0F), random.range(0.5F, 8.0F)}));
        }

        const math::Mat4 parent = math::Mat4::compose({10.0F, 0.0F, -5.0F}, math::Quat::fromAxisAngle(math::Vec3::up(), 0.4F), {2.0F, 2.0F, 2.0F});
        const math::Mat4 viewProjection = math::Mat4::perspective({.aspect = 16.0F / 9.0F, .farPlane = 400.0F}) * math::Mat4::lookAt({0.0F, 20.0F, 0.0F}, {100.0F, 0.0F, -100.0F});
        const math::Frustum3D frustum = math::Frustum3D::fromMatrix(viewProjection, math::Mat4::DepthRange::ZeroToOne);
        std::vector<math::Mat4> worlds(kCount);
        std::vector<math::Vec3> mapped(kCount);
        std::vector<std::uint32_t> visible(kCount);
        std::size_t kept = 0;

        std::printf("Batch math instructions: %.*s\n", static_cast<int>(math::MatrixBatch::getInstructions().size()), math::MatrixBatch::getInstructions().data());
        // clang-format off
        BenchmarkTable::measure("Parent times 100000 matrices, scalar", 20, [&] {
            for (std::size_t index = 0; index < kCount; ++index) {
                worlds[index] = parent * matrices[index];
            }
        });
        BenchmarkTable::measure("Parent times 100000 matrices, batch", 20, [&] { math::MatrixBatch::multiply(parent, matrices, worlds); });
        BenchmarkTable::measure("Apply a matrix to 100000 points, scalar", 20, [&] {
            for (std::size_t index = 0; index < kCount; ++index) {
                mapped[index] = viewProjection.apply(points[index]);
            }
        });
        BenchmarkTable::measure("Apply a matrix to 100000 points, batch", 20, [&] { math::MatrixBatch::transformPoints(viewProjection, points, mapped); });
        BenchmarkTable::measure("Cull 100000 boxes, scalar", 20, [&] {
            kept = 0;
            for (std::size_t index = 0; index < kCount; ++index) {
                if (frustum.classify(boxes[index]) != math::Frustum3D::Containment::Outside) {
                    visible[kept] = static_cast<std::uint32_t>(index);
                    ++kept;
                }
            }
        });
        BenchmarkTable::measure("Cull 100000 boxes, batch", 20, [&] { kept = frustum.cull(boxes, visible); });
        // clang-format on
        std::printf("Boxes inside the frustum: %zu of %zu\n", kept, kCount);
    }
};

int BenchmarkProgram::run(int, char**) {
    return AlgorithmBenchmark::run();
}

} // namespace haylen::bench
