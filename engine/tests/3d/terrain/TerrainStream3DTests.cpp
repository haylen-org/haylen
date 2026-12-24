#include <gtest/gtest.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "HillsPlugin.h"
#include "haylen/3d/terrain/Terrain3D.hpp"
#include "haylen/3d/terrain/Terrain3DPlugin.hpp"
#include "haylen/3d/terrain/TerrainStream3D.hpp"
#include "haylen/3d/terrain/TerrainTiles3D.hpp"
#include "haylen/3d/terrain/TileSource3D.hpp"
#include "haylen/3d/terrain/TileSources3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::terrain3d {

// Streams the tiles of a large world from sources of C++ and of a plugin of C while the app plays.
class TerrainStream3DTest : public ::testing::Test {
  protected:
    using Key = TerrainTiles3D::Key;

    // A world whose tiles are as high as their columns, which holds its workers while its gate is closed and refuses the tiles of a row.
    class GatedSource final : public TileSource3D {
      public:
        void fill(Key key, Terrain3D& tile) override {
            std::unique_lock lock(mutex);
            ++inside;
            most = std::max(most, inside);
            asked.push_back(key);
            changed.notify_all();
            static_cast<void>(changed.wait_for(lock, kBound, [this] { return open; }));
            --inside;
            if (refusedRow == key.row) {
                throw std::runtime_error("The file of the tile is damaged.");
            }

            tile.setHeights(std::vector<float>(tile.getHeights().size(), static_cast<float>(key.column)));
        }

        void setOpen(bool value) {
            const std::scoped_lock lock(mutex);
            open = value;
            changed.notify_all();
        }

        [[nodiscard]] bool waitForCalls(int count) {
            std::unique_lock lock(mutex);
            return changed.wait_for(lock, kBound, [&] { return inside == count; });
        }

        [[nodiscard]] int getMost() {
            const std::scoped_lock lock(mutex);
            return most;
        }

        [[nodiscard]] std::ptrdiff_t countAsked(Key key) {
            const std::scoped_lock lock(mutex);
            return std::ranges::count(asked, key);
        }

        std::atomic<int> refusedRow = 1000;

      private:
        static constexpr std::chrono::seconds kBound{20};

        std::mutex mutex;
        std::condition_variable changed;
        std::vector<Key> asked;
        int inside = 0;
        int most = 0;
        bool open = true;
    };

    [[nodiscard]] TerrainStream3D& play(std::shared_ptr<TileSource3D> source, int maxJobs = 4) {
        return listen(std::make_unique<TerrainStream3D>(app.engine().getJobs(), tiles, std::move(source), TerrainStream3D::Options{.maxJobs = maxJobs}));
    }

    [[nodiscard]] TerrainStream3D& listen(std::unique_ptr<TerrainStream3D> made) {
        stream = std::move(made);
        stream->changed.connect([this](const TerrainStream3D::Change& change) { heard.push_back({.event = change.event, .key = change.key, .error = std::string(change.error)}); });
        return *stream;
    }

    [[nodiscard]] bool arrive() {
        return app.frameUntil([this] { return stream->getPendingCount() == 0; });
    }

    struct Heard {
        TerrainStream3D::Event event{};
        Key key{};
        std::string error;
    };

    [[nodiscard]] std::ptrdiff_t count(TerrainStream3D::Event event) const {
        return std::ranges::count(heard, event, &Heard::event);
    }

    static constexpr math::Vec3 kHome{8.0F, 0.0F, 8.0F};

    test::EngineFixture app{{}, nullptr, {.appPlugins = {{.id = "c-hills", .entry = &haylen_plugin_c_hills}}}};
    std::shared_ptr<TerrainTiles3D> tiles = std::make_shared<TerrainTiles3D>(TerrainTiles3D::Options{.tile = {.resolution = 17, .size = 16.0F, .height = 10.0F, .position = {}, .chunkCells = 4}, .loadRadius = 10.0F, .unloadRadius = 20.0F});
    std::shared_ptr<GatedSource> gated = std::make_shared<GatedSource>();
    std::vector<Heard> heard;
    std::unique_ptr<TerrainStream3D> stream;
};

TEST_F(TerrainStream3DTest, LoadsTheTilesAroundTheViewerNearestFirstWithinItsBoundOfJobs) {
    gated->setOpen(false);
    TerrainStream3D& streamed = play(gated, 1);
    streamed.update(kHome);
    ASSERT_TRUE(gated->waitForCalls(1));
    EXPECT_EQ(gated->countAsked({0, 0}), 1);
    EXPECT_EQ(streamed.getPendingCount(), 5U);
    gated->setOpen(true);
    ASSERT_TRUE(arrive());
    EXPECT_EQ(gated->getMost(), 1);
    EXPECT_EQ(tiles->getTiles().size(), 5U);
    EXPECT_EQ(count(TerrainStream3D::Event::Placed), 5);
    EXPECT_EQ(tiles->getHeight(24.0F, 8.0F), 1.0F);

    const test::AllocationTracker tracker;
    streamed.update({8.5F, 0.0F, 8.0F});
    EXPECT_EQ(tracker.getAllocations(), 0U);
}

TEST_F(TerrainStream3DTest, DropsATileThatTheViewerLeftBehindWhileItLoadedAndLoadsItAnewOnTheWayBack) {
    gated->setOpen(false);
    TerrainStream3D& streamed = play(gated, 1);
    streamed.update(kHome);
    ASSERT_TRUE(gated->waitForCalls(1));
    streamed.update({1000.0F, 0.0F, 8.0F});
    streamed.update(kHome);
    gated->setOpen(true);
    ASSERT_TRUE(arrive());
    EXPECT_EQ(gated->countAsked({0, 0}), 2);
    EXPECT_EQ(tiles->getTiles().size(), 5U);
    EXPECT_EQ(count(TerrainStream3D::Event::Placed), 5);
    EXPECT_EQ(count(TerrainStream3D::Event::Released), 0);

    streamed.update({1000.0F, 0.0F, 8.0F});
    EXPECT_EQ(count(TerrainStream3D::Event::Released), 5);
}

TEST_F(TerrainStream3DTest, GoesOnPastATileThatFailsAndAsksForItAgainOnceTheViewerComesBack) {
    gated->refusedRow = 1;
    TerrainStream3D& streamed = play(gated);
    streamed.update(kHome);
    ASSERT_TRUE(arrive());
    EXPECT_EQ(tiles->getTiles().size(), 4U);
    const auto failed = std::ranges::find(heard, TerrainStream3D::Event::Failed, &Heard::event);
    ASSERT_NE(failed, heard.end());
    EXPECT_EQ(failed->key, (Key{0, 1}));
    EXPECT_EQ(failed->error, "The file of the tile is damaged.");

    streamed.update(kHome);
    EXPECT_EQ(streamed.getPendingCount(), 0U);
    gated->refusedRow = 1000;
    streamed.update({1000.0F, 0.0F, 8.0F});
    streamed.update(kHome);
    ASSERT_TRUE(arrive());
    EXPECT_NE(tiles->find({0, 1}), nullptr);
}

TEST_F(TerrainStream3DTest, TakesTheTilesThatASourceRefusedAsItLeftFromTheNextSourceOfItsName) {
    TileSources3D& sources = app.engine().getService<Terrain3DPlugin>().getTileSources();
    const core::LifetimeSource owner;
    core::Connection added = sources.add("studio.world", gated, owner.getLifetime());
    gated->setOpen(false);
    gated->refusedRow = 0;
    TerrainStream3D& streamed = listen(std::make_unique<TerrainStream3D>(app.engine().getJobs(), tiles, sources, "studio.world", TerrainStream3D::Options{.maxJobs = 1}));
    streamed.update(kHome);
    ASSERT_TRUE(gated->waitForCalls(1));
    added.disconnect();
    static_cast<void>(sources.add("studio.world", std::make_shared<GatedSource>(), owner.getLifetime()));
    gated->setOpen(true);
    ASSERT_TRUE(arrive());
    EXPECT_EQ(tiles->getTiles().size(), 5U);
    EXPECT_EQ(count(TerrainStream3D::Event::Failed), 0);
}

TEST_F(TerrainStream3DTest, APluginBringsTheGroundOfALargeWorldAndItsTilesWaitWhileItIsAway) {
    const HaylenObject object = app.engine().findObject(core::Names::intern(TEST_HILLS_SERVICE));
    const auto& hills = *static_cast<const TestHillsTable*>(object.table);
    TerrainStream3D& streamed = listen(std::make_unique<TerrainStream3D>(app.engine().getJobs(), tiles, app.engine().getService<Terrain3DPlugin>().getTileSources(), TEST_HILLS_SOURCE, TerrainStream3D::Options{}));
    streamed.update({40.0F, 0.0F, 24.0F});
    ASSERT_TRUE(arrive());
    EXPECT_EQ(tiles->getHeight(40.0F, 24.0F), 21.0F);

    ASSERT_EQ(hills.setPresent(object.self, false, nullptr), HAYLEN_RESULT_OK);
    streamed.update({56.0F, 0.0F, 24.0F});
    app.frames(3);
    EXPECT_EQ(streamed.getPendingCount(), 3U);
    EXPECT_EQ(tiles->getHeight(40.0F, 24.0F), 21.0F);
    EXPECT_EQ(count(TerrainStream3D::Event::Failed), 0);

    ASSERT_EQ(hills.setPresent(object.self, true, nullptr), HAYLEN_RESULT_OK);
    streamed.update({56.0F, 0.0F, 24.0F});
    ASSERT_TRUE(arrive());
    EXPECT_EQ(tiles->getHeight(56.0F, 40.0F), 32.0F);
    const auto failed = std::ranges::find(heard, TerrainStream3D::Event::Failed, &Heard::event);
    ASSERT_NE(failed, heard.end());
    EXPECT_EQ(failed->error, "The hills end after column 3.");
}

} // namespace haylen::terrain3d
