#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "3d/navigation/recast/Backend3D.hpp"
#include "haylen/3d/navigation/Crowd3D.hpp"
#include "haylen/3d/navigation/NavMesh3D.hpp"
#include "haylen/3d/navigation/NavMeshSettings3D.hpp"
#include "haylen/3d/navigation/NavObstacle3D.hpp"
#include "haylen/3d/navigation/NavVolume3D.hpp"
#include "haylen/3d/navigation/SourceGeometry3D.hpp"
#include "haylen/3d/navigation/VolumeSearch3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/BenchmarkProgram.hpp"
#include "support/BenchmarkTable.hpp"

namespace haylen::bench {

// Times the 3D navigation on the CPU: the bake of a navigation mesh, its paths, the steps of a crowd of 2000 agents on one thread and on the job system, the tiles that a moving obstacle rebuilds, and the bake and the paths of a volume that flying agents cross.
class Navigation3DBenchmark final {
  public:
    static int run() {
        core::JobSystem jobs([](const std::string& message) { std::fprintf(stderr, "%s\n", message.c_str()); });
        BenchmarkTable::printTitles("Algorithm");
        measureNavigation3D(jobs);
        return 0;
    }

  private:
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
        BenchmarkTable::measureCold("3D navmesh bake 200x200 m, 300 boxes, one thread", 3, [&] { static_cast<void>(navigation3d::NavMesh3D::build(backend, yard, settings)); });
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
            static_cast<void>(mesh.findPath(trips[trip].first, trips[trip].second));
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
        BenchmarkTable::measureCold("3D volume bake 200x40x200 m, one thread", 3, [&] { static_cast<void>(navigation3d::NavVolume3D::build(towers, settings)); });
        BenchmarkTable::measureCold("3D volume bake 200x40x200 m, job system", 3, [&] { static_cast<void>(navigation3d::NavVolume3D::build(towers, settings, &jobs)); });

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
};

int BenchmarkProgram::run(int, char**) {
    return Navigation3DBenchmark::run();
}

} // namespace haylen::bench
