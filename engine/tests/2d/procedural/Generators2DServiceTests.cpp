#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <vector>

#include "haylen/2d/procedural/Generators2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::procedural2d {

// Plugins of every language make the grids of 2D maps through `haylen.procedural2d.Generators2D`, and the same seed makes the same grid.
class Generators2DServiceTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.frames(1);
        generators = fixture.engine().getClient<Generators2DClient>();
    }

    // The result that a call fails with, or `HAYLEN_RESULT_OK` for a call that worked.
    [[nodiscard]] static HaylenResult resultOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    }

    [[nodiscard]] static std::vector<std::int32_t> copyOf(const Generators2DClient::Grid& grid) {
        return {grid.cells.begin(), grid.cells.end()};
    }

    static void collectRoom(void* user, const void* item) {
        static_cast<std::vector<Generators2DClient::Room>*>(user)->push_back(Generators2DClient::Room::fromC(*static_cast<const HaylenProcedural2DGenerators2DRoom*>(item)));
    }

    test::EngineFixture fixture;
    Generators2DClient generators;
};

TEST_F(Generators2DServiceTest, MakesCavesWalksDungeonsAndMazesThatTheSeedRepeats) {
    const Generators2DClient::CaveOptions cave{.width = 24, .height = 16, .fillChance = 0.45F, .steps = 4, .birthLimit = 5, .survivalLimit = 4, .solidBorder = true, .seed = 3, .next = nullptr};
    const std::vector<std::int32_t> first = copyOf(generators.generateCave(cave));
    const Generators2DClient::Grid again = generators.generateCave(cave);
    EXPECT_EQ(again.width, 24);
    EXPECT_EQ(again.height, 16);
    EXPECT_EQ(copyOf(again), first);
    EXPECT_EQ(first.front(), 1);

    const Generators2DClient::Grid walk = generators.generateWalk({.width = 20, .height = 20, .coverage = 0.3F, .walkers = 2, .maxSteps = 100000, .seed = 5, .next = nullptr});
    EXPECT_GT(std::ranges::count(walk.cells, 0), 0);
    EXPECT_EQ(resultOf([&] { static_cast<void>(generators.generateWalk({.width = 2, .height = 20, .coverage = 0.3F, .walkers = 1, .maxSteps = 10, .seed = 0, .next = nullptr})); }), HAYLEN_RESULT_INVALID);

    std::vector<Generators2DClient::Room> rooms;
    const Generators2DClient::DungeonOptions layout{.method = DungeonMethod2D::Bsp, .width = 60, .height = 40, .minimumRoomSize = 4, .maximumRoomSize = 8, .minimumLeafSize = 10, .maximumRooms = 8, .roomAttempts = 100, .padding = 1, .seed = 9, .next = nullptr};
    const Generators2DClient::Grid dungeon = generators.generateDungeon(HaylenSink{.write = &Generators2DServiceTest::collectRoom, .user = &rooms}, layout);
    ASSERT_FALSE(rooms.empty());
    const Generators2DClient::Room& room = rooms.front();
    EXPECT_EQ(dungeon.cells[static_cast<std::size_t>(room.y * dungeon.width + room.x)], 0);

    const Generators2DClient::Grid maze = generators.generateMaze({.columns = 5, .rows = 4, .algorithm = MazeAlgorithm2D::Kruskal, .seed = 1, .next = nullptr});
    EXPECT_EQ(maze.width, 11);
    EXPECT_EQ(maze.height, 9);
    EXPECT_EQ(maze.cells[static_cast<std::size_t>(1 * maze.width + 1)], 0);
}

TEST_F(Generators2DServiceTest, CollapsesASampleAndPicksTheVariantsOfAnAutotile) {
    const std::array<std::int32_t, 4> stripes{0, 1, 0, 1};
    const Generators2DClient::Grid sample{.width = 4, .height = 1, .cells = stripes, .next = nullptr};
    const Generators2DClient::Grid filled = generators.collapse(sample, {.width = 6, .height = 3, .periodic = true, .attempts = 10, .seed = 2, .next = nullptr});
    ASSERT_EQ(filled.cells.size(), 18U);
    for (std::size_t index = 1; index < 6; ++index) {
        EXPECT_NE(filled.cells[index], filled.cells[index - 1]);
    }

    const std::array<std::int32_t, 9> plus{0, 1, 0, 1, 1, 1, 0, 1, 0};
    const Generators2DClient::Grid variants = generators.autotile({.width = 3, .height = 3, .cells = plus, .next = nullptr}, {.value = 1, .corners = false, .edgesMatch = false, .next = nullptr});
    EXPECT_EQ(variants.cells[4], 15);
    EXPECT_EQ(variants.cells[0], -1);
    EXPECT_EQ(variants.cells[1], 4);

    const std::array<std::int32_t, 3> few{1, 1, 1};
    EXPECT_EQ(resultOf([&] { static_cast<void>(generators.autotile({.width = 2, .height = 2, .cells = few, .next = nullptr}, {.value = 1, .corners = true, .edgesMatch = true, .next = nullptr})); }), HAYLEN_RESULT_INVALID);
}

} // namespace haylen::procedural2d
