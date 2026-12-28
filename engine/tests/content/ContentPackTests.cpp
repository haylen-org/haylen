#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/assets/Handle.hpp"
#include "haylen/assets/LoadError.hpp"
#include "haylen/assets/LoadState.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/content/ContentManager.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "io/CompositePackage.hpp"
#include "support/ContentAppFixture.hpp"
#include "support/StorePackSource.hpp"

namespace haylen::content {

// An app without a server whose expansion is a pack that a store installs next to the app, or leaves out for a player who does not own it.
class ContentPackTest : public test::ContentAppFixture {
  protected:
    ContentPackTest() {
        shipExpansion();
    }

    // Loads an asset of the expansion and returns the error of the load, empty once the asset loaded.
    [[nodiscard]] std::string loadIsland() {
        const assets::Handle<std::shared_ptr<const core::Json>> island = engine->getAssets().loadAsync<std::shared_ptr<const core::Json>>("json", "expansion/island.json");
        if (!frameUntil([&island] { return island.getState() != assets::LoadState::Loading; })) {
            throw std::runtime_error("The load of the island never ended.");
        }

        const assets::LoadError* failure = island.getError();
        return failure != nullptr ? failure->what() : std::string();
    }
};

TEST_F(ContentPackTest, AsksItsSourcesForAPackThatAnAssetNeeds) {
    run(shipped.getPath() / "app");
    ASSERT_TRUE(frameUntil([this] { return hasStarted(); }));
    const auto other = std::make_shared<test::StorePackSource>();
    const auto store = std::make_shared<test::StorePackSource>();
    store->install("expansion", shipped.getPath() / "packs" / "expansion");
    const core::Connection first = engine->getContent().addPackSource(other);
    const core::Connection second = engine->getContent().addPackSource(store);

    // The load never names the store: the source that delivers nothing passes the pack on to the next one, which installs it.
    EXPECT_EQ(loadIsland(), "");
    EXPECT_EQ(other->getRequests(), 1);
    EXPECT_EQ(store->getRequests(), 1);
    EXPECT_TRUE(engine->getContent().isLocal("expansion/island.json"));
    EXPECT_EQ(engine->getAssets().load<std::shared_ptr<const core::Json>>("json", "expansion/island.json")->at("palms"), 7);
}

TEST_F(ContentPackTest, FailsALoadWhoseSourceFailsOrGoesAway) {
    run(shipped.getPath() / "app");
    ASSERT_TRUE(frameUntil([this] { return hasStarted(); }));
    const auto broken = std::make_shared<test::StorePackSource>();
    broken->fail("The store is offline.");
    core::Connection connection = engine->getContent().addPackSource(broken);
    EXPECT_EQ(loadIsland(), "The store is offline.");
    connection.disconnect();
    const auto misplaced = std::make_shared<test::StorePackSource>();
    misplaced->install("expansion", shipped.getPath() / "missing");
    core::Connection elsewhere = engine->getContent().addPackSource(misplaced);
    EXPECT_NE(loadIsland().find("which is no folder"), std::string::npos);
    elsewhere.disconnect();

    // A source that its connection removes while the store downloads counts as one that delivers nothing, and its late answer changes nothing.
    const auto slow = std::make_shared<test::StorePackSource>();
    slow->install("expansion", shipped.getPath() / "packs" / "expansion");
    slow->hold();
    core::Connection waiting = engine->getContent().addPackSource(slow);
    const assets::Handle<std::shared_ptr<const core::Json>> island = engine->getAssets().loadAsync<std::shared_ptr<const core::Json>>("json", "expansion/island.json");
    ASSERT_TRUE(frameUntil([&slow] { return slow->getRequests() == 1; }));
    waiting.disconnect();
    ASSERT_TRUE(frameUntil([&island] { return island.getState() != assets::LoadState::Loading; }));
    ASSERT_NE(island.getError(), nullptr);
    const std::string failure = island.getError()->what();
    EXPECT_NE(failure.find("no source of packs delivered the pack"), std::string::npos) << failure;
    slow->answer();
    engine->frame(1.0 / 60.0);
    EXPECT_FALSE(engine->getContent().isLocal("expansion/island.json"));

    // The end of its owner removes a source the same way, and it is never asked again.
    core::LifetimeSource owner;
    const auto owned = std::make_shared<test::StorePackSource>();
    owned->install("expansion", shipped.getPath() / "packs" / "expansion");
    owned->hold();
    const core::Connection ownedConnection = engine->getContent().addPackSource(owned, owner.getLifetime());
    const assets::Handle<std::shared_ptr<const core::Json>> abandoned = engine->getAssets().loadAsync<std::shared_ptr<const core::Json>>("json", "expansion/island.json");
    ASSERT_TRUE(frameUntil([&owned] { return owned->getRequests() == 1; }));
    owner.end();
    ASSERT_TRUE(frameUntil([&abandoned] { return abandoned.getState() != assets::LoadState::Loading; }));
    EXPECT_NE(abandoned.getError(), nullptr);
    EXPECT_NE(loadIsland(), "");
    EXPECT_EQ(owned->getRequests(), 1);
    EXPECT_FALSE(ownedConnection.isConnected());
}

TEST_F(ContentPackTest, StartsWithoutAPackThatIsNotInstalledAndReadsOneThatArrives) {
    run(shipped.getPath() / "app");
    ASSERT_TRUE(frameUntil([this] { return hasStarted(); })) << "A pack never holds back the start.";
    EXPECT_FALSE(engine->getContent().isLocal("expansion/island.json"));
    const std::string failure = loadIsland();
    EXPECT_NE(failure.find("no server"), std::string::npos) << failure;

    // A store delivers the pack while the app runs, and its assets load from the folder it installed them into.
    EXPECT_THROW(engine->getContent().addPackFolder(shipped.getPath() / "missing"), std::runtime_error);
    engine->getContent().addPackFolder(shipped.getPath() / "packs" / "expansion");
    EXPECT_TRUE(engine->getContent().isLocal("expansion/island.json"));
    EXPECT_EQ(engine->getAssets().load<std::shared_ptr<const core::Json>>("json", "expansion/island.json")->at("palms"), 7);

    // The store installs the pack into the folder of packs next to the app, which the runtime reads with the release.
    auto files = std::make_shared<io::CompositePackage>("app", std::vector<std::shared_ptr<const io::Package>>{io::Package::openDirectory(shipped.getPath() / "app"), io::Package::openDirectory(shipped.getPath() / "packs" / "expansion")});
    run(files);
    ASSERT_TRUE(frameUntil([this] { return hasStarted(); }));
    EXPECT_TRUE(engine->getContent().isLocal("expansion/island.json"));
    EXPECT_EQ(engine->getAssets().load<std::shared_ptr<const core::Json>>("json", "expansion/island.json")->at("palms"), 7);
}

} // namespace haylen::content
