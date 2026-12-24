#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "OutpostPlugin.h"
#include "haylen/3d/procedural/Erosion3D.hpp"
#include "haylen/3d/procedural/Generators3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::procedural3d {

// Plugins of every language make worlds through `haylen.procedural3d.Generators3D`, such as the outpost that a plugin of C puts on a hill.
class Generators3DServiceTest : public ::testing::Test {
  protected:
    static constexpr auto kCompleted = static_cast<std::uint32_t>(Generators3DClient::Outcome::Completed);
    static constexpr auto kUnsolved = static_cast<std::uint32_t>(Generators3DClient::Outcome::Unsolved);

    [[nodiscard]] const TestOutpostTable& getOutpost() const {
        return *static_cast<const TestOutpostTable*>(outpost.table);
    }

    [[nodiscard]] const TestOutpostWorld& getWorld() const {
        return *getOutpost().getWorld(outpost.self);
    }

    [[nodiscard]] bool waitForAnswers(std::uint32_t count) {
        return app.frameUntil([this, count] { return getWorld().answers >= count; });
    }

    [[nodiscard]] std::int32_t getBlock(int x, int y, int z) const {
        return std::span(getWorld().blocks)[static_cast<std::size_t>((z * TEST_OUTPOST_LAYERS + y) * TEST_OUTPOST_SIDE + x)];
    }

    [[nodiscard]] std::int32_t getRoom(int x, int y, int z) const {
        return std::span(getWorld().house)[static_cast<std::size_t>((z * TEST_OUTPOST_HOUSE_FLOORS + y) * TEST_OUTPOST_HOUSE_SIDE + x)];
    }

    static void keepText(void* user, HaylenString told, HaylenString) {
        static_cast<std::string*>(user)->assign(told.data, told.size);
    }

    test::EngineFixture app{{}, nullptr, {.appPlugins = {{.id = "c-outpost", .entry = &haylen_plugin_c_outpost}}}};
    HaylenObject outpost = app.engine().findObject(core::Names::intern(TEST_OUTPOST_SERVICE));
    std::string message;
    HaylenError failure{.user = &message, .write = &keepText};
};

TEST_F(Generators3DServiceTest, APluginWearsAHillAndTurnsItIntoBlocks) {
    ASSERT_EQ(getOutpost().makeGround(outpost.self, &failure), HAYLEN_RESULT_OK) << message;
    ASSERT_TRUE(waitForAnswers(2));
    const TestOutpostWorld& world = getWorld();
    ASSERT_EQ(world.groundOutcome, kCompleted) << static_cast<const char*>(world.sentence);
    ASSERT_EQ(world.blocksOutcome, kCompleted) << static_cast<const char*>(world.sentence);

    const std::span<const float> hill(world.hill);
    std::vector<float> expected(hill.begin(), hill.end());
    const Erosion3D::Rain rain{.seed = 11, .drops = 400, .radius = 2};
    static_cast<void>(Erosion3D::erode(expected, {.width = TEST_OUTPOST_SIDE, .depth = TEST_OUTPOST_SIDE}, {.rain = rain}));
    const std::span<const float> ground(world.ground);
    EXPECT_TRUE(std::ranges::equal(ground, expected));
    EXPECT_FALSE(std::ranges::equal(ground, hill));

    // Every column stands as high as the worn ground, with grass over dirt over stone, and the caves opened some of the stone alone.
    int caves = 0;
    for (int z = 0; z < TEST_OUTPOST_SIDE; ++z) {
        for (int x = 0; x < TEST_OUTPOST_SIDE; ++x) {
            const int top = static_cast<int>(std::floor(ground[static_cast<std::size_t>(z * TEST_OUTPOST_SIDE + x)] + 0.5F)) - 1;
            ASSERT_EQ(getBlock(x, top + 1, z), 0) << x << ", " << z;
            ASSERT_EQ(getBlock(x, top, z), TEST_OUTPOST_GRASS) << x << ", " << z;
            ASSERT_EQ(getBlock(x, top - 1, z), TEST_OUTPOST_DIRT) << x << ", " << z;
            for (int y = 0; y < top - 2; ++y) {
                caves += getBlock(x, y, z) == 0 ? 1 : 0;
            }
        }
    }

    EXPECT_GT(caves, 0);
}

TEST_F(Generators3DServiceTest, APluginBuildsAHouseWhoseRoomsNeverFloat) {
    ASSERT_EQ(getOutpost().buildHouse(outpost.self, &failure), HAYLEN_RESULT_OK) << message;
    ASSERT_TRUE(waitForAnswers(1));
    ASSERT_EQ(getWorld().houseOutcome, kCompleted) << static_cast<const char*>(getWorld().sentence);
    EXPECT_EQ(getRoom(0, 2, 0), 1);
    for (int z = 0; z < TEST_OUTPOST_HOUSE_SIDE; ++z) {
        for (int x = 0; x < TEST_OUTPOST_HOUSE_SIDE; ++x) {
            for (int y = 1; y < TEST_OUTPOST_HOUSE_FLOORS; ++y) {
                EXPECT_TRUE(getRoom(x, y, z) == 0 || getRoom(x, y - 1, z) == 1) << x << ", " << y << ", " << z;
            }
        }
    }

    ASSERT_EQ(getOutpost().buildImpossibleHouse(outpost.self, &failure), HAYLEN_RESULT_OK) << message;
    ASSERT_TRUE(waitForAnswers(2));
    EXPECT_EQ(getWorld().houseOutcome, kUnsolved);
    EXPECT_NE(std::string(static_cast<const char*>(getWorld().sentence)).find("Allow more attempts"), std::string::npos);
}

TEST_F(Generators3DServiceTest, RefusesAGroundWithoutAHeightForEachSample) {
    EXPECT_EQ(getOutpost().makeBrokenGround(outpost.self, &failure), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(message, "A ground of 18 by 17 samples has 289 heights. Give it one height for each sample.");
    app.frames(2);
    EXPECT_EQ(getWorld().answers, 0U);
}

} // namespace haylen::procedural3d
