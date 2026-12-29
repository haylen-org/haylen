#include <vector>

#include "2d/physics/box2d/Backend2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/Terrain2D.hpp"
#include "haylen/2d/procedural/Region2D.hpp"
#include "haylen/2d/procedural/Scatter2D.hpp"
#include "haylen/2d/procedural/WaveFunctionCollapse2D.hpp"
#include "haylen/math/Delaunay2D.hpp"
#include "haylen/math/MarchingSquares.hpp"
#include "haylen/math/Noise2D.hpp"
#include "haylen/math/PoissonDisk2D.hpp"
#include "haylen/math/Random.hpp"
#include "support/BenchmarkProgram.hpp"
#include "support/BenchmarkTable.hpp"

namespace haylen::bench {

// Times the heavy procedural algorithms on the CPU and prints the average time of each.
class ProceduralBenchmark final {
  public:
    static int run() {
        BenchmarkTable::printTitles("Algorithm");

        const procedural2d::WaveFunctionCollapse2D::Rules coast = coastRules();
        // clang-format off
        BenchmarkTable::measure("Wave function collapse 64x64, 3 tiles", 10, [&coast] {
            math::Random random(1);
            static_cast<void>(procedural2d::WaveFunctionCollapse2D::generate(coast, {.width = 64, .height = 64}, random));
        });
        BenchmarkTable::measure("Poisson disk 2048x2048, distance 16", 10, [] {
            math::Random random(2);
            static_cast<void>(math::PoissonDisk2D::sample({.area = {0.0F, 0.0F, 2048.0F, 2048.0F}, .minimumDistance = 16.0F}, random));
        });
        BenchmarkTable::measure("Poisson disk 2048x2048, distance 16 to 64", 10, [] {
            math::Random random(3);
            math::PoissonDisk2D::Options options{.area = {0.0F, 0.0F, 2048.0F, 2048.0F}, .minimumDistance = 16.0F, .maximumDistance = 64.0F};
            options.distance = [](math::Vec2 point) { return 16.0F + point.x / 2048.0F * 48.0F; };
            static_cast<void>(math::PoissonDisk2D::sample(options, random));
        });
        BenchmarkTable::measure("Scatter random 4096x4096, 0.001 per unit", 10, [] {
            math::Random random(4);
            static_cast<void>(procedural2d::Scatter2D::generate(procedural2d::Region2D::rect({0.0F, 0.0F, 4096.0F, 4096.0F}), {.density = 0.001F, .weights = {1.0F, 2.0F, 3.0F}}, random));
        });
        // clang-format on

        const std::vector<float> field = noiseField(1024);
        BenchmarkTable::measure("Marching squares 1024x1024 noise field", 10, [&field] { static_cast<void>(math::MarchingSquares::trace(field, 1024, 1024, {.threshold = 0.0F})); });

        const std::vector<math::Vec2> points = randomPoints(100000);
        BenchmarkTable::measure("Delaunay 100000 points", 5, [&points] { static_cast<void>(math::Delaunay2D(points)); });

        measureTerrain();
        return 0;
    }

  private:
    [[nodiscard]] static procedural2d::WaveFunctionCollapse2D::Rules coastRules() {
        procedural2d::WaveFunctionCollapse2D::Rules rules(3);
        for (const auto direction : {procedural2d::WaveFunctionCollapse2D::Direction::Right, procedural2d::WaveFunctionCollapse2D::Direction::Down}) {
            rules.allow(0, 0, direction);
            rules.allow(1, 1, direction);
            rules.allow(2, 2, direction);
            rules.allow(0, 1, direction);
            rules.allow(1, 0, direction);
            rules.allow(1, 2, direction);
            rules.allow(2, 1, direction);
        }

        return rules;
    }

    [[nodiscard]] static std::vector<float> noiseField(int size) {
        const math::Noise2D noise(5);
        std::vector<float> values;
        values.reserve(static_cast<std::size_t>(size) * static_cast<std::size_t>(size));
        for (int y = 0; y < size; ++y) {
            for (int x = 0; x < size; ++x) {
                values.push_back(noise.fractal(static_cast<float>(x) / 64.0F, static_cast<float>(y) / 64.0F, {}));
            }
        }

        return values;
    }

    [[nodiscard]] static std::vector<math::Vec2> randomPoints(int count) {
        math::Random random(6);
        std::vector<math::Vec2> points;
        points.reserve(static_cast<std::size_t>(count));
        for (int index = 0; index < count; ++index) {
            points.push_back({random.range(0.0F, 10000.0F), random.range(0.0F, 10000.0F)});
        }

        return points;
    }

    // Builds a 2048 by 1024 terrain once, then carves one crater at a time and rebuilds the chunks it touched, the way an explosion does.
    static void measureTerrain() {
        physics2d::box2d::Backend2D backend;
        physics2d::PhysicsWorld2D world({}, backend);
        physics2d::Terrain2D terrain(world, {.columns = 513, .rows = 257, .cellSize = 4.0F, .chunkSize = 32});
        const std::vector<math::Vec2> ground{{0.0F, 300.0F}, {2048.0F, 300.0F}, {2048.0F, 1024.0F}, {0.0F, 1024.0F}};

        // clang-format off
        BenchmarkTable::measureCold("Terrain fill and build 513x257, 128 chunks", 1, [&terrain, &ground] {
            terrain.fill(ground);
            static_cast<void>(terrain.update());
        });
        // clang-format on

        math::Random random(7);
        // clang-format off
        BenchmarkTable::measure("Terrain carve radius 24 and update", 200, [&terrain, &random] {
            terrain.carve(math::Circle2D{{random.range(100.0F, 1948.0F), random.range(300.0F, 900.0F)}, 24.0F});
            static_cast<void>(terrain.update());
        });
        // clang-format on
    }
};

int BenchmarkProgram::run(int, char**) {
    return ProceduralBenchmark::run();
}

} // namespace haylen::bench
