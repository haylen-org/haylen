#include <gtest/gtest.h>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/procedural/CellularAutomaton2D.hpp"
#include "haylen/2d/procedural/DrunkardWalk2D.hpp"
#include "haylen/2d/procedural/Dungeon2D.hpp"
#include "haylen/2d/procedural/Maze2D.hpp"
#include "haylen/2d/procedural/Placement2D.hpp"
#include "haylen/2d/procedural/Region2D.hpp"
#include "haylen/2d/procedural/Scatter2D.hpp"
#include "haylen/2d/procedural/WaveFunctionCollapse2D.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/math/Noise2D.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::procedural2d {

// Holds the hash of what each generator of 2D maps makes from one seed, which is the same to the bit on every platform, so the players of a game with one seed walk through one map.
class GeneratorHashes2DTest : public ::testing::Test {
  protected:
    struct Generator {
        std::string_view name{};
        std::uint64_t hash = 0;
        std::uint64_t (*generate)() = nullptr;
    };

    static void mix(core::Fnv1a<std::uint64_t>& hash, float value) {
        hash.mix(std::uint64_t{std::bit_cast<std::uint32_t>(value)});
    }

    static void mix(core::Fnv1a<std::uint64_t>& hash, math::Vec2 value) {
        mix(hash, value.x);
        mix(hash, value.y);
    }

    static std::uint64_t hashCells(const spatial2d::CellGrid2D& grid) {
        core::Fnv1a<std::uint64_t> hash;
        for (const std::int32_t cell : grid.getValues()) {
            hash.mix(static_cast<std::uint64_t>(cell));
        }
        return hash.getValue();
    }

    static std::uint64_t hashMaze(MazeAlgorithm2D algorithm) {
        math::Random random(3);
        return hashCells(Maze2D::generate(31, 17, algorithm, random).toGrid());
    }

    static std::uint64_t hashDungeon(DungeonMethod2D method) {
        math::Random random(8);
        return hashCells(Dungeon2D::generate({.method = method, .width = 72, .height = 50}, random).grid);
    }

    static std::uint64_t hashCave() {
        math::Random random(21);
        return hashCells(CellularAutomaton2D::generate({.width = 60, .height = 40}, random));
    }

    static std::uint64_t hashWalk() {
        math::Random random(5);
        return hashCells(DrunkardWalk2D::generate({.width = 60, .height = 40, .walkers = 3}, random));
    }

    // Sea, sand and grass, where sand keeps the other two apart, with weights that a float does not hold exactly.
    static std::uint64_t hashWaves() {
        WaveFunctionCollapse2D::Rules rules(3);
        for (const auto direction : {WaveFunctionCollapse2D::Direction::Right, WaveFunctionCollapse2D::Direction::Down}) {
            for (const auto& [first, second] : std::vector<std::pair<std::size_t, std::size_t>>{{0, 0}, {0, 1}, {1, 0}, {1, 1}, {1, 2}, {2, 1}, {2, 2}}) {
                rules.allow(first, second, direction);
            }
        }

        rules.setWeight(0, 2.3F);
        rules.setWeight(1, 0.7F);
        rules.setWeight(2, 1.9F);
        math::Random random(9);
        const std::optional<spatial2d::CellGrid2D> tiles = WaveFunctionCollapse2D::generate(rules, {.width = 24, .height = 16}, random);
        return tiles ? hashCells(*tiles) : 0;
    }

    static std::uint64_t hashScatter() {
        const std::vector<std::vector<math::Vec2>> outline{{{0.0F, 0.0F}, {900.0F, 40.0F}, {760.0F, 620.0F}, {90.0F, 540.0F}}};
        const math::Noise2D noise(4);
        math::Random random(12);
        const auto share = [noise](math::Vec2 point) { return noise.fractal(point.x * 0.01F, point.y * 0.01F, {.octaves = 3}) * 0.5F + 0.5F; };
        const std::vector<Scatter2D::Point> points = Scatter2D::generate(Region2D::polygon(outline), {.method = Scatter2D::Method::Poisson, .spacing = 14.0F, .maximumSpacing = 40.0F, .densityMap = share, .exclusions = {Region2D::ring({400.0F, 300.0F}, 50.0F, 90.0F)}, .weights = {3.0F, 1.0F}}, random);
        core::Fnv1a<std::uint64_t> hash;
        for (const Scatter2D::Point& point : points) {
            mix(hash, point.position);
            hash.mix(std::uint64_t{point.type});
        }
        return hash.getValue();
    }

    static std::uint64_t hashPlacement() {
        Placement2D::Options options{.area = {0.0F, 0.0F, 900.0F, 600.0F}};
        options.kinds.push_back({.count = 60, .footprint = {.kind = Placement2D::Shape::Kind::Rectangle, .size = {40.0F, 18.0F}}, .spacing = 6.0F, .rotate = true});
        options.kinds.push_back({.count = 90, .footprint = {.radius = 9.0F}, .spacing = 3.0F});
        math::Random random(15);
        core::Fnv1a<std::uint64_t> hash;
        for (const Placement2D::Entity& entity : Placement2D::place(options, random).entities) {
            hash.mix(std::uint64_t{entity.kind});
            mix(hash, entity.position);
            mix(hash, entity.rotation);
        }
        return hash.getValue();
    }
};

TEST_F(GeneratorHashes2DTest, EveryGeneratorMakesTheSameMapOnEveryPlatform) {
    // clang-format off
    const std::vector<Generator> generators{
        {"mazeBacktracker", 4854718492846304167U, [] { return hashMaze(MazeAlgorithm2D::Backtracker); }},
        {"mazePrim", 2968421945834498983U, [] { return hashMaze(MazeAlgorithm2D::Prim); }},
        {"mazeKruskal", 5912106918355570859U, [] { return hashMaze(MazeAlgorithm2D::Kruskal); }},
        {"dungeonBsp", 6085125558260205260U, [] { return hashDungeon(DungeonMethod2D::Bsp); }},
        {"dungeonPlacement", 16573181208097766796U, [] { return hashDungeon(DungeonMethod2D::Placement); }},
        {"cellularAutomaton", 10803249796385001328U, [] { return hashCave(); }},
        {"drunkardWalk", 5772971512888285457U, [] { return hashWalk(); }},
        {"waveFunctionCollapse", 10546225955282296854U, [] { return hashWaves(); }},
        {"scatter", 8197885682689069364U, [] { return hashScatter(); }},
        {"placement", 14349706657625325844U, [] { return hashPlacement(); }},
    };
    // clang-format on
    for (const Generator& generator : generators) {
        SCOPED_TRACE(generator.name);
        EXPECT_EQ(generator.generate(), generator.hash);
    }
}

} // namespace haylen::procedural2d
