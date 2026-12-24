#include <gtest/gtest.h>
#include <lua.hpp>

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "content/HttpTransportPlugin.hpp"
#include "content/UpdateTexts.hpp"
#include "haylen/assets/Handle.hpp"
#include "haylen/assets/LoadError.hpp"
#include "haylen/assets/LoadState.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/content/ContentManager.hpp"
#include "haylen/content/DownloadsClient.hpp"
#include "haylen/content/TransferClient.hpp"
#include "haylen/content/TransportClient.hpp"
#include "haylen/content/TransportProvider.hpp"
#include "haylen/content/UpdateScreenClient.hpp"
#include "haylen/content/UpdateScreenProvider.hpp"
#include "haylen/content/UpdateScreensClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/AppError.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/core/StartHolds.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/io/MountsClient.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/platform/Event.hpp"
#include "support/ContentAppFixture.hpp"
#include "support/LogListener.hpp"
#include "support/LuaFixture.hpp"
#include "support/Owners.hpp"
#include "support/PluginPackage.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::content {

class ContentManagerTest : public test::ContentAppFixture {
  protected:
    // A plugin that provides the transport of the content in the place of the transport of the engine, which counts the requests that it hands to a transport over HTTP.
    class CountingTransportPlugin final : public haylen::core::Plugin, public haylen::content::TransportProvider {
      public:
        void define(haylen::core::PluginDefinition& definition) override {
            definition.setId("tests.counting-transport");
            definition.provide(haylen::content::TransportClient::kName, getObject());
        }

        void start(haylen::core::Engine& running) override {
            http.start(running);
        }

        void stop(haylen::core::Engine& running) override {
            http.stop(running);
        }

        [[nodiscard]] haylen::content::TransferClient fetch(const haylen::content::TransportClient::Request& request, HaylenCallback events) override {
            ++fetches;
            return http.fetch(request, events);
        }

        int fetches = 0;

      private:
        haylen::content::HttpTransportPlugin http;
    };

    // Adds the counting transport to the next run and chooses it over the transport of the engine.
    void chooseCountingTransport() {
        // clang-format off
        configurePlugins = [this](haylen::core::PluginSet& plugins) {
            auto plugin = std::make_unique<CountingTransportPlugin>();
            countingTransport = plugin.get();
            plugins.add(std::move(plugin));
            plugins.choose(haylen::content::TransportClient::kName, "tests.counting-transport");
        };
        // clang-format on
    }

    // A plugin that shows the wait for the content on a screen of its own, which records what the content plugin hands it.
    class WaitingScreenPlugin final : public haylen::core::Plugin, public haylen::content::UpdateScreenProvider {
      public:
        void define(haylen::core::PluginDefinition& definition) override {
            definition.setId("tests.waiting-screen");
            definition.require(haylen::content::UpdateScreensClient::kName, screensObject);
        }

        void start(haylen::core::Engine&) override {
            getScreens().add(getClient(), getOwner());
        }

        void show() override {
            showing = true;
        }

        void update(const haylen::content::UpdateScreenClient::Progress& progress) override {
            failed = progress.failed;
            status = std::string(progress.status);
        }

        void render() override {
            ++renders;
        }

        void hide() noexcept override {
            showing = false;
        }

        [[nodiscard]] haylen::content::UpdateScreensClient getScreens() const {
            return haylen::content::UpdateScreensClient(screensObject);
        }

        bool showing = false;
        bool failed = false;
        std::string status;
        int renders = 0;

      private:
        HaylenObject screensObject{};
    };

    // Runs a release with a map that downloads on demand, whose tileset names an image that the decoder of the map reads, and brings the map alone.
    void runForest() {
        for (auto& [path, bytes] : getForest()) {
            game[path] = std::move(bytes);
        }

        releaseGame();
        run(ship());
        ASSERT_TRUE(frameUntil([this] { return hasStarted(); }));
        std::optional<haylen::core::Result<void, haylen::content::Error>> brought;
        engine->getContent().acquire({"levels/forest.tmj"}, {}, [&brought](haylen::core::Result<void, haylen::content::Error> result) { brought = std::move(result); });
        ASSERT_TRUE(frameUntil([&brought] { return brought.has_value(); }));
        ASSERT_TRUE(brought->isOk()) << brought->getFailure().what();
        ASSERT_FALSE(engine->getContent().isLocal("levels/trees.tsj"));
    }

    CountingTransportPlugin* countingTransport = nullptr;
};

TEST_F(ContentManagerTest, StartsAtOnceWhenTheRequiredContentShipsWithTheApp) {
    run(ship());
    ASSERT_TRUE(frameUntil([this] { return hasStarted(); }));
    EXPECT_EQ(engine->getContent().getProgress().totalBytes, 0U) << "Nothing downloads when the required content ships with the app.";
    EXPECT_TRUE(engine->getContent().isProtected());
    EXPECT_EQ(engine->getContent().getGeneration(), 1U);
    EXPECT_TRUE(engine->getContent().isLocal("data/config.json"));
    EXPECT_FALSE(engine->getContent().isLocal("levels/forest.json"));
}

TEST_F(ContentManagerTest, HoldsTheStartUntilTheRequiredContentDownloads) {
    run(shipWithoutContent());

    EXPECT_FALSE(hasStarted());
    EXPECT_TRUE(engine->getContent().isHoldingStart());
    ASSERT_TRUE(frameUntil([this] { return hasStarted(); }));
    EXPECT_FALSE(engine->getContent().isHoldingStart());
    EXPECT_EQ(engine->getAssets().text("data/config.json"), R"({"level": 1})");
}

TEST_F(ContentManagerTest, DownloadsThroughTheTransportThatTheAppChooses) {
    chooseCountingTransport();
    run(shipWithoutContent());

    ASSERT_TRUE(frameUntil([this] { return hasStarted(); }));
    ASSERT_NE(countingTransport, nullptr);
    EXPECT_GT(countingTransport->fetches, 0);
    EXPECT_EQ(engine->getAssets().text("data/config.json"), R"({"level": 1})");
}

TEST_F(ContentManagerTest, DownloadsOverHttpWithoutATransportOfAPlugin) {
    run(shipWithoutContent());

    ASSERT_TRUE(frameUntil([this] { return hasStarted(); }));
    const HaylenObject transport = engine->findObject(haylen::core::Names::intern(haylen::content::TransportClient::kName));
    EXPECT_NE(dynamic_cast<haylen::content::HttpTransportPlugin*>(haylen::content::TransportProvider::findProvider(transport)), nullptr);
}

// A plugin that adds an update screen shows the wait in place of the screen of the engine, and its retry downloads again.
TEST_F(ContentManagerTest, ShowsTheWaitOnTheUpdateScreenOfAPlugin) {
    WaitingScreenPlugin* screen = nullptr;
    // clang-format off
    configurePlugins = [&screen](haylen::core::PluginSet& plugins) {
        auto plugin = std::make_unique<WaitingScreenPlugin>();
        screen = plugin.get();
        plugins.add(std::move(plugin));
    };
    // clang-format on
    setPacksStatus(503);
    run(shipWithoutContent());

    ASSERT_NE(screen, nullptr);
    ASSERT_TRUE(frameUntil([&screen] { return screen->failed; }));
    EXPECT_TRUE(screen->showing);
    EXPECT_GT(screen->renders, 0);
    EXPECT_EQ(screen->status, haylen::content::UpdateTexts(*engine).getStatus(engine->getContent()));

    setPacksStatus(0);
    screen->getScreens().perform(haylen::content::UpdateScreensClient::Action::Retry);
    ASSERT_TRUE(frameUntil([this] { return hasStarted(); }));
    EXPECT_FALSE(screen->showing);
}

TEST_F(ContentManagerTest, ShowsWhyTheRequiredContentCannotDownloadAndTriesAgain) {
    setPacksStatus(503);
    run(shipWithoutContent());

    ASSERT_TRUE(frameUntil([this] { return engine->getContent().getStatus() == haylen::content::ContentManager::Status::Failed; }));
    EXPECT_FALSE(hasStarted());
    ASSERT_TRUE(engine->getContent().getError());
    EXPECT_TRUE(engine->getContent().getError()->isRetryable());

    // The update screen offers to try again, which the keyboard, a gamepad and a TV remote press with the focus on its first button.
    setPacksStatus(0);
    engine->handleEvent({.type = haylen::platform::Event::Type::KeyDown, .key = haylen::input::Key::Enter});
    engine->frame(1.0 / 60.0);
    EXPECT_NE(engine->getContent().getStatus(), haylen::content::ContentManager::Status::Failed);
    ASSERT_TRUE(frameUntil([this] { return hasStarted(); }));
}

// A device without room for the content that the app needs to start says how much room it needs before the download fills it.
TEST_F(ContentManagerTest, RefusesToDownloadTheRequiredContentWithoutRoomForIt) {
    storeRoom = 1024;
    run(shipWithoutContent());

    ASSERT_TRUE(frameUntil([this] { return engine->getContent().getStatus() == haylen::content::ContentManager::Status::Failed; }));
    const std::optional<haylen::content::Error>& error = engine->getContent().getError();
    ASSERT_TRUE(error);
    EXPECT_EQ(error->getCode(), haylen::content::Error::Code::InsufficientStorage) << error->what();
    ASSERT_TRUE(error->getDetails().requiredBytes);

    const haylen::content::UpdateTexts texts(*engine);
    const std::string status = texts.getStatus(engine->getContent());
    const std::string expected = "The device needs " + texts.getSize(*error->getDetails().requiredBytes) + " of free room";
    EXPECT_NE(status.find(expected), std::string::npos) << status;
}

// A device that refused the content store leaves the app without updates, and a check says so instead of asking for a server that the app already names.
TEST_F(ContentManagerTest, TellsThatAnAppWithoutItsStoreHasNoUpdates) {
    storeRefused = true;
    run(ship());
    ASSERT_TRUE(frameUntil([this] { return hasStarted(); }));

    try {
        engine->getContent().check([](const haylen::core::Result<std::optional<haylen::content::ContentManager::Update>, haylen::content::Error>&) { ADD_FAILURE() << "A check that cannot start never answers."; });
        FAIL() << "A check without the store raises.";
    } catch (const std::runtime_error& error) {
        EXPECT_STREQ(error.what(), "The content store of the app could not be opened on this device, so it has no updates. The log of the app tells why.");
    }
}

TEST_F(ContentManagerTest, LoadsAnAssetOnDemandOnlyAsynchronously) {
    run(ship());
    engine->frame(1.0 / 60.0);

    try {
        static_cast<void>(*engine->getAssets().load<std::shared_ptr<const haylen::core::Json>>("json", "levels/forest.json"));
        FAIL() << "A synchronous load never waits for a download.";
    } catch (const std::runtime_error& error) {
        EXPECT_NE(std::string(error.what()).find("loadAsync"), std::string::npos) << error.what();
    }

    const haylen::assets::Handle<std::shared_ptr<const haylen::core::Json>> forest = engine->getAssets().loadAsync<std::shared_ptr<const haylen::core::Json>>("json", "levels/forest.json");
    ASSERT_TRUE(frameUntil([&forest] { return forest.getState() != haylen::assets::LoadState::Loading; }));
    ASSERT_EQ(forest.getError(), nullptr) << forest.getError()->what();
    EXPECT_EQ(forest.get()->at("trees"), 12);
    EXPECT_TRUE(engine->getContent().isLocal("levels/forest.json"));
    EXPECT_EQ(engine->getAssets().load<std::shared_ptr<const haylen::core::Json>>("json", "levels/forest.json")->at("trees"), 12);

    // The statistics count the reads of the content and the downloads that brought the level and the music it prefetches.
    ASSERT_TRUE(frameUntil([this] { return engine->getContent().getStatistics().pendingDownloads == 0; }));
    const haylen::content::ContentManager::Statistics statistics = engine->getContent().getStatistics();
    EXPECT_GE(statistics.openShards, 1U);
    EXPECT_GE(statistics.decodedChunks, 2U);
    EXPECT_GT(statistics.decodedBytes, 0U);
    EXPECT_GT(statistics.decodeMilliseconds, 0.0);
    EXPECT_EQ(statistics.activeReads, 0U);
    EXPECT_GT(statistics.downloadedBytes, 0U);
    EXPECT_EQ(statistics.wantedRecords, 0U);
    EXPECT_EQ(statistics.activeTransfers, 0U);
}

TEST_F(ContentManagerTest, LoadsTheAssetsThatOnlyAMountedPackageHolds) {
    const haylen::io::MemoryPackage levels("castle-mod", {{"content/levels/castle.json", test::TestFiles::bytes(R"({"towers": 4})")}});
    test::PluginPackage mod(levels);
    run(ship());
    engine->frame(1.0 / 60.0);
    engine->getClient<haylen::io::MountsClient>().add("castle-mod", mod.getClient(), test::Owners::make(*engine));

    EXPECT_TRUE(engine->getContent().isLocal("levels/castle.json"));
    EXPECT_EQ(engine->getAssets().load<std::shared_ptr<const haylen::core::Json>>("json", "levels/castle.json")->at("towers"), 4);

    // The package of the mod outlives the engine that reads it.
    stop();
}

// A level of a mod covers one that downloads on demand, so nothing asks a server that never answers for the original, and the original is missing again once the mod leaves.
TEST_F(ContentManagerTest, ReadsAMountedFileWithoutTheDownloadOfTheOneThatItCovers) {
    const haylen::io::MemoryPackage levels("forest-mod", {{"content/levels/forest.json", test::TestFiles::bytes(R"({"trees": 3})")}});
    test::PluginPackage mod(levels);
    server.setStalls(true);
    run(ship());
    ASSERT_TRUE(frameUntil([this] { return hasStarted(); }));
    ASSERT_FALSE(engine->getContent().isLocal("levels/forest.json"));

    const auto mounts = engine->getClient<haylen::io::MountsClient>();
    const HaylenHandle mount = mounts.add("forest-mod", mod.getClient(), test::Owners::make(*engine));
    EXPECT_TRUE(engine->getContent().isLocal("levels/forest.json"));
    EXPECT_EQ(engine->getAssets().load<std::shared_ptr<const haylen::core::Json>>("json", "levels/forest.json")->at("trees"), 3);

    std::optional<haylen::core::Result<void, haylen::content::Error>> brought;
    engine->getContent().acquire({"levels/forest.json"}, {}, [&brought](haylen::core::Result<void, haylen::content::Error> result) { brought = std::move(result); });
    ASSERT_TRUE(frameUntil([&brought] { return brought.has_value(); }));
    EXPECT_TRUE(brought->isOk());

    mounts.remove(mount);
    EXPECT_FALSE(engine->getContent().isLocal("levels/forest.json"));

    // The package of the mod outlives the engine that reads it.
    stop();
}

// A streamed texture reads its large levels long after it loaded, when the system may have removed them, and they come back once the server is within reach again.
TEST_F(ContentManagerTest, BringsBackTheLevelsOfAStreamedTextureThatLeftTheDevice) {
    game["content/levels/brick.ktx2"] = test::TestFiles::ktxTexture(1024);
    releaseGame();
    run(ship());
    ASSERT_TRUE(frameUntil([this] { return hasStarted(); }));

    const haylen::assets::Handle<haylen::graphics::Texture> loaded = engine->getAssets().loadAsync<haylen::graphics::Texture>("texture", "levels/brick.ktx2", {.options = {{"stream", true}}});
    ASSERT_TRUE(frameUntil([&loaded] { return loaded.getState() != haylen::assets::LoadState::Loading; }));
    ASSERT_EQ(loaded.getError(), nullptr) << loaded.getError()->what();
    const haylen::graphics::Texture brick = loaded.get();
    EXPECT_EQ(brick.getLoadedLevel(), 4);

    setPacksStatus(503);
    engine->handleEvent({.type = haylen::platform::Event::Type::Suspended});
    std::filesystem::remove_all(storeFolder.getPath() / "segments");
    engine->handleEvent({.type = haylen::platform::Event::Type::Resumed});
    ASSERT_TRUE(frameUntil([this] { return !engine->getContent().isLocal("levels/brick.ktx2"); }));
    server.clearExchanges();
    // clang-format off
    const auto show = [&](const std::function<bool()>& condition) {
        return frameUntil([&] {
            engine->getGraphics().requestLevels(brick);
            return condition();
        });
    };
    // clang-format on
    ASSERT_TRUE(show([this] { return !server.getExchanges().empty() && engine->getContent().getStatistics().pendingDownloads == 0; }));
    EXPECT_EQ(brick.getLoadedLevel(), 4);

    setPacksStatus(0);
    engine->handleEvent({.type = haylen::platform::Event::Type::NetworkChanged, .online = false});
    engine->handleEvent({.type = haylen::platform::Event::Type::NetworkChanged, .online = true});
    EXPECT_TRUE(show([&brick] { return brick.getLoadedLevel() == 0; }));
}

TEST_F(ContentManagerTest, PreloadsAGroupWhoseAssetsDownload) {
    run(ship());
    engine->frame(1.0 / 60.0);
    const haylen::core::Json manifest = haylen::core::Json::parse(R"({"groups": {"forest": ["levels/", "data/config.json"]}})");
    engine->getAssets().defineGroups(haylen::core::JsonReader(manifest, "groups.json"));

    std::vector<float> fractions;
    std::optional<std::vector<std::string>> errors;
    engine->getAssets().preload("forest", [&fractions](float fraction) { fractions.push_back(fraction); }, [&errors](std::vector<std::string> failed) { errors = std::move(failed); });
    ASSERT_TRUE(frameUntil([&errors] { return errors.has_value(); }));

    EXPECT_TRUE(errors->empty());
    ASSERT_FALSE(fractions.empty());
    EXPECT_FLOAT_EQ(fractions.back(), 1.0F);
    EXPECT_TRUE(std::ranges::is_sorted(fractions));
    EXPECT_TRUE(engine->getContent().isLocal("levels/forest.json"));
}

// Only the map tells its tileset and only the tileset tells its image, so the files come down in rounds, while a synchronous load of the map fails with the name of the file that it lacks.
TEST_F(ContentManagerTest, BringsTheFilesThatAnAssetNamesWithIt) {
    runForest();
    haylen::assets::Manager& assets = engine->getAssets();
    try {
        static_cast<void>(assets.hold("tiled", "levels/forest.tmj"));
        FAIL() << "A synchronous load never waits for the files that its asset names.";
    } catch (const haylen::assets::LoadError& error) {
        EXPECT_EQ(error.getProblem(), haylen::assets::LoadError::Problem::NotLocal);
        EXPECT_NE(std::string(error.what()).find("The asset \"levels/forest.tmj\" needs the file \"levels/trees.tsj\""), std::string::npos) << error.what();
    }

    assets.defineGroup("forest", {{.path = "levels/forest.tmj"}});
    std::optional<std::vector<std::string>> errors;
    assets.preload("forest", {}, [&errors](std::vector<std::string> failed) { errors = std::move(failed); });
    ASSERT_TRUE(frameUntil([&errors] { return errors.has_value(); }));
    EXPECT_EQ(*errors, std::vector<std::string>{});
    EXPECT_TRUE(engine->getContent().isLocal("levels/trees.tsj"));
    EXPECT_TRUE(engine->getContent().isLocal("levels/trees.png"));
    EXPECT_NO_THROW(static_cast<void>(assets.hold("tiled", "levels/forest.tmj")));
}

TEST_F(ContentManagerTest, NamesTheFileOfAnAssetThatDoesNotComeDown) {
    runForest();
    setPacksStatus(503);
    const auto forest = engine->getAssets().holdAsync("tiled", "levels/forest.tmj", {});
    ASSERT_TRUE(frameUntil([&forest] { return forest.getState() != haylen::assets::LoadState::Loading; }));
    ASSERT_NE(forest.getError(), nullptr);
    EXPECT_EQ(forest.getError()->getProblem(), haylen::assets::LoadError::Problem::Download);
    EXPECT_NE(std::string(forest.getError()->what()).find("The asset \"levels/forest.tmj\" needs files that did not come down: \"levels/trees.tsj\"."), std::string::npos) << forest.getError()->what();
}

TEST_F(ContentManagerTest, DownloadsPrefetchedContentInTheBackground) {
    run(ship());
    ASSERT_TRUE(frameUntil([this] { return engine->getContent().isLocal("music/theme.ogg"); }));
    EXPECT_FALSE(engine->getContent().isLocal("levels/forest.json"));
    EXPECT_EQ(engine->getAssets().bytes("music/theme.ogg"), game.at("content/music/theme.ogg"));
}

TEST_F(ContentManagerTest, APluginBringsContentThroughTheContract) {
    run(ship());
    ASSERT_TRUE(frameUntil([this] { return hasStarted(); }));
    const auto downloads = engine->getClient<haylen::content::DownloadsClient>();
    EXPECT_FALSE(downloads.isLocal("levels/forest.json"));
    engine->getAssets().defineGroup("forest", {{.path = "levels/forest.json"}});
    EXPECT_FALSE(downloads.isGroupLocal("forest"));

    std::optional<std::string> finished;
    const std::array<HaylenString, 1> paths{haylen::core::ContractValues::toC("levels/forest.json")};
    downloads.prefetch(paths, 0, haylen::core::ContractCallback::make<haylen::content::DownloadsClient::Finished>([&finished](const haylen::content::DownloadsClient::Finished& answer) { finished = std::string(answer.message); }));
    ASSERT_TRUE(frameUntil([&finished] { return finished.has_value(); }));
    EXPECT_EQ(*finished, "");
    EXPECT_TRUE(downloads.isLocal("levels/forest.json"));
    EXPECT_TRUE(downloads.isGroupLocal("forest"));
    EXPECT_THROW(downloads.apply(), haylen::core::ContractError);
}

TEST_F(ContentManagerTest, TriesTheRequiredContentAgainWhenTheNetworkComesBack) {
    setPacksStatus(503);
    run(shipWithoutContent());
    ASSERT_TRUE(frameUntil([this] { return engine->getContent().getStatus() == haylen::content::ContentManager::Status::Failed; }));

    setPacksStatus(0);
    engine->handleEvent({.type = haylen::platform::Event::Type::NetworkChanged, .online = false});
    engine->handleEvent({.type = haylen::platform::Event::Type::NetworkChanged, .online = true});
    EXPECT_EQ(engine->getContent().getStatus(), haylen::content::ContentManager::Status::Downloading);
    ASSERT_TRUE(frameUntil([this] { return hasStarted(); }));
}

TEST_F(ContentManagerTest, StopsPrefetchingInTheBackgroundAndGoesOnOnceActive) {
    server.setStalls(true);
    run(ship());
    ASSERT_TRUE(frameUntil([this] { return engine->getContent().getStatistics().pendingDownloads == 1; }));

    engine->handleEvent({.type = haylen::platform::Event::Type::Suspended});
    EXPECT_EQ(engine->getContent().getStatistics().pendingDownloads, 0U) << "The background downloads stop with the app.";
    EXPECT_FALSE(engine->getContent().isLocal("music/theme.ogg"));

    server.setStalls(false);
    engine->handleEvent({.type = haylen::platform::Event::Type::Resumed});
    ASSERT_TRUE(frameUntil([this] { return engine->getContent().isLocal("music/theme.ogg"); }));
}

TEST_F(ContentManagerTest, CountsTheShardsAndChunksThatTheDeviceHoldsAndLacks) {
    server.setStalls(true);
    run(ship());
    haylen::content::ContentManager::Statistics statistics;
    // clang-format off
    ASSERT_TRUE(frameUntil([this, &statistics] {
        statistics = engine->getContent().getStatistics();
        return statistics.installedShards > 0;
    }));
    // clang-format on
    EXPECT_GT(statistics.remoteShards, 0U) << "The shards of the level and the music stay with the server.";
    EXPECT_GE(statistics.missingChunks, 2U) << "The level and the music are not on the device.";
    EXPECT_GE(statistics.pendingPrefetch, 1U);
    EXPECT_LT(statistics.pendingPrefetch, statistics.missingChunks) << "The level loads on demand, so only the music is prefetched.";

    server.setStalls(false);
    // clang-format off
    ASSERT_TRUE(frameUntil([this, &statistics] {
        statistics = engine->getContent().getStatistics();
        return statistics.pendingPrefetch == 0;
    }));
    // clang-format on
    EXPECT_TRUE(engine->getContent().isLocal("music/theme.ogg"));
    EXPECT_GE(statistics.missingChunks, 1U) << "The level still waits for the app to load it.";
}

// Apple systems such as iOS and tvOS may empty the caches of an app while it is suspended, so the content that the app needs comes down again once it is active.
TEST_F(ContentManagerTest, BringsBackTheContentThatTheDeviceRemovedInTheBackground) {
    run(shipWithoutContent());
    // The music that the app prefetches is on the device too, so only what the engine brings back downloads after the app resumes.
    ASSERT_TRUE(frameUntil([this] { return hasStarted() && engine->getContent().isLocal("music/theme.ogg") && engine->getContent().getStatistics().pendingDownloads == 0; }));
    ASSERT_TRUE(engine->getContent().isLocal("data/config.json"));

    engine->handleEvent({.type = haylen::platform::Event::Type::Suspended});
    std::filesystem::remove_all(storeFolder.getPath() / "segments");
    server.clearExchanges();
    engine->handleEvent({.type = haylen::platform::Event::Type::Resumed});
    // clang-format off
    ASSERT_TRUE(frameUntil([this] {
        return !server.getExchanges().empty() && engine->getContent().getStatistics().pendingDownloads == 0 && engine->getContent().isLocal("data/config.json");
    })) << "The removed content downloads again.";
    // clang-format on
    EXPECT_TRUE(std::filesystem::is_directory(storeFolder.getPath() / "segments")) << "The content that came back is in the folder of the store again.";
    EXPECT_EQ(engine->getAssets().load<std::shared_ptr<const haylen::core::Json>>("json", "data/config.json")->at("level"), 1);
    EXPECT_EQ(engine->getContent().getStatus(), haylen::content::ContentManager::Status::Idle);
}

TEST_F(ContentManagerTest, BringsBackTheRemovedContentOnceTheNetworkReturns) {
    run(shipWithoutContent());
    ASSERT_TRUE(frameUntil([this] { return hasStarted() && engine->getContent().getStatistics().pendingDownloads == 0; }));

    engine->handleEvent({.type = haylen::platform::Event::Type::Suspended});
    std::filesystem::remove_all(storeFolder.getPath() / "segments");
    setPacksStatus(503);
    engine->handleEvent({.type = haylen::platform::Event::Type::Resumed});
    ASSERT_TRUE(frameUntil([this] { return engine->getContent().getStatus() == haylen::content::ContentManager::Status::Failed; }));

    setPacksStatus(0);
    engine->handleEvent({.type = haylen::platform::Event::Type::NetworkChanged, .online = false});
    engine->handleEvent({.type = haylen::platform::Event::Type::NetworkChanged, .online = true});
    ASSERT_TRUE(frameUntil([this] { return engine->getContent().getStatus() == haylen::content::ContentManager::Status::Idle; }));
    EXPECT_TRUE(engine->getContent().isLocal("data/config.json"));
}

TEST_F(ContentManagerTest, ForgetsTheFailureOnceTheAppBroughtTheRemovedContentBackItself) {
    run(shipWithoutContent());
    ASSERT_TRUE(frameUntil([this] { return hasStarted() && engine->getContent().getStatistics().pendingDownloads == 0; }));

    engine->handleEvent({.type = haylen::platform::Event::Type::Suspended});
    std::filesystem::remove_all(storeFolder.getPath() / "segments");
    setPacksStatus(503);
    engine->handleEvent({.type = haylen::platform::Event::Type::Resumed});
    ASSERT_TRUE(frameUntil([this] { return engine->getContent().getStatus() == haylen::content::ContentManager::Status::Failed; }));

    setPacksStatus(0);
    std::optional<bool> brought;
    engine->getContent().acquire({"data/config.json"}, {}, [&brought](const haylen::core::Result<void, haylen::content::Error>& result) { brought = result.isOk(); });
    ASSERT_TRUE(frameUntil([&brought] { return brought.has_value(); }));
    EXPECT_TRUE(*brought);

    engine->handleEvent({.type = haylen::platform::Event::Type::Suspended});
    engine->handleEvent({.type = haylen::platform::Event::Type::Resumed});
    EXPECT_TRUE(frameUntil([this] { return engine->getContent().getStatus() == haylen::content::ContentManager::Status::Idle; }));
}

TEST_F(ContentManagerTest, RefusesToBringAnAssetWithoutRoomForIt) {
    storeRoom = 1024;
    run(ship());
    engine->frame(1.0 / 60.0);

    const haylen::assets::Handle<std::shared_ptr<const haylen::core::Json>> forest = engine->getAssets().loadAsync<std::shared_ptr<const haylen::core::Json>>("json", "levels/forest.json");
    ASSERT_TRUE(frameUntil([&forest] { return forest.getState() != haylen::assets::LoadState::Loading; }));
    ASSERT_NE(forest.getError(), nullptr);
    const std::string failure = forest.getError()->what();
    EXPECT_NE(failure.find("1024 are free"), std::string::npos) << failure;
    EXPECT_FALSE(engine->getContent().isLocal("levels/forest.json"));
}

TEST_F(ContentManagerTest, LogsAPrefetchThatFailsWhileNothingAwaitsItAndKeepsTheAppRunning) {
    run(ship());
    ASSERT_TRUE(frameUntil([this] { return hasStarted(); }));
    setPacksStatus(503);

    std::vector<std::string> lines;
    // clang-format off
    test::LogListener listener([&lines](haylen::core::Log::Level level, std::string_view line) {
        if (level == haylen::core::Log::Level::Warning && line.find("ahead of time") != std::string_view::npos) {
            lines.emplace_back(line);
        }
    });
    // clang-format on
    lua_State* L = engine->getService<lua::ScriptPlugin>().getState();
    ASSERT_EQ(luaL_dostring(L, "require('haylen.content').prefetchAsync({'levels/forest.json'})"), LUA_OK) << lua_tostring(L, -1);
    const bool logged = frameUntil([&lines] { return !lines.empty(); });

    for (int frame = 0; frame < 30; ++frame) {
        engine->frame(1.0 / 60.0);
    }

    listener.stop();
    ASSERT_TRUE(logged);
    ASSERT_EQ(lines.size(), 1U);
    EXPECT_NE(lines.front().find("The asset \"levels/forest.json\" did not reach the device ahead of time: "), std::string::npos) << lines.front();
    EXPECT_NE(lines.front().find("503"), std::string::npos) << lines.front();
    EXPECT_EQ(engine->getError(), nullptr) << "A prefetch that nothing awaits never stops the app.";
}

TEST_F(ContentManagerTest, RejectsAPrefetchWithTheFailureThatDescribesIt) {
    run(ship());
    ASSERT_TRUE(frameUntil([this] { return hasStarted(); }));
    setPacksStatus(503);

    lua_State* L = engine->getService<lua::ScriptPlugin>().getState();
    // clang-format off
    ASSERT_EQ(luaL_dostring(L, R"lua(
        require('async').spawn(function()
            local done, message, failure = require('haylen.content').prefetchAsync({'levels/forest.json'}):await()
            prefetched = {done = done, message = message, code = failure.code, status = failure.data.httpStatus, retryable = failure.data.retryable, pack = failure.data.packId, record = failure.data.storedId, text = failure.message}
        end)
    )lua"), LUA_OK) << lua_tostring(L, -1);
    ASSERT_TRUE(frameUntil([L] {
        lua_getglobal(L, "prefetched");
        const bool settled = lua_istable(L, -1);
        lua_pop(L, 1);
        return settled;
    }));

    lua_getglobal(L, "prefetched");
    const auto field = [L](const char* name) {
        lua_getfield(L, -1, name);
        std::string value = lua_isstring(L, -1) != 0 ? lua_tostring(L, -1) : (lua_isboolean(L, -1) ? (lua_toboolean(L, -1) != 0 ? "true" : "false") : "nil");
        lua_pop(L, 1);
        return value;
    };
    // clang-format on
    EXPECT_EQ(field("done"), "nil");
    EXPECT_EQ(field("code"), "unexpectedHttpStatus");
    EXPECT_EQ(field("status"), "503");
    EXPECT_EQ(field("retryable"), "true");
    EXPECT_EQ(field("pack").size(), haylen::content::Digest::kSize * 2);
    EXPECT_EQ(field("record").size(), haylen::content::Digest::kSize * 2);
    EXPECT_EQ(field("text"), field("message"));
    lua_pop(L, 1);
}

TEST_F(ContentManagerTest, UpdatesFromTheChannelAndAppliesTheUpdateOnRestart) {
    Files update = game;
    update["content/data/config.json"] = test::TestFiles::bytes(R"({"level": 2})");
    publish(update);
    run(ship());
    engine->frame(1.0 / 60.0);

    std::vector<std::uint64_t> ready;
    const haylen::core::ScopedConnection listener(engine->getEvents().on<haylen::content::ContentManager::ContentUpdateReady>([&ready](const haylen::content::ContentManager::ContentUpdateReady& announced, haylen::core::EventBus::Event&) { ready.push_back(announced.generation); }));

    // Whoever asks for an update that installs already waits for that install, so the app hears of it once.
    std::vector<haylen::core::Result<void, haylen::content::Error>> downloaded;
    for (int call = 0; call < 2; ++call) {
        engine->getContent().download({}, [&downloaded](haylen::core::Result<void, haylen::content::Error> result) { downloaded.push_back(std::move(result)); });
    }

    ASSERT_TRUE(frameUntil([&downloaded] { return downloaded.size() == 2; }));
    for (const haylen::core::Result<void, haylen::content::Error>& result : downloaded) {
        ASSERT_TRUE(result.isOk()) << result.getFailure().what();
    }

    engine->frame(1.0 / 60.0);

    EXPECT_EQ(ready, std::vector<std::uint64_t>{2});
    EXPECT_FALSE(engine->getContent().getUpdate()) << "An installed update is no update to install.";
    EXPECT_EQ(engine->getContent().getStatus(), haylen::content::ContentManager::Status::Ready);
    EXPECT_EQ(engine->getAssets().text("data/config.json"), R"({"level": 1})");
    engine->getContent().apply();
    EXPECT_TRUE(engine->isRestartRequested());

    run(ship());
    engine->frame(1.0 / 60.0);
    EXPECT_EQ(engine->getContent().getGeneration(), 2U);
    EXPECT_EQ(engine->getAssets().text("data/config.json"), R"({"level": 2})");
}

TEST_F(ContentManagerTest, LeavesAnUpdateToTheAppWhereTheStoreKeepsNothingForTheNextStart) {
    game = makeGame(true);
    releaseGame();
    Files update = game;
    update["content/data/config.json"] = test::TestFiles::bytes(R"({"level": 2})");
    publish(update);
    storePersistent = false;

    int reasons = 0;
    // clang-format off
    test::LogListener log([&reasons](haylen::core::Log::Level, std::string_view line) {
        reasons += line.find("does not download by itself") != std::string_view::npos ? 1 : 0;
    });
    // clang-format on
    run(ship());
    ASSERT_TRUE(frameUntil([this] { return engine->getContent().getUpdate().has_value(); }));

    for (int frame = 0; frame < 30; ++frame) {
        engine->frame(1.0 / 60.0);
    }

    log.stop();
    const std::uint64_t offered = engine->getContent().getUpdate()->generation;
    EXPECT_EQ(reasons, 1);
    EXPECT_EQ(engine->getContent().getStatus(), haylen::content::ContentManager::Status::Idle);

    std::optional<haylen::core::Result<void, haylen::content::Error>> downloaded;
    engine->getContent().download({}, [&downloaded](haylen::core::Result<void, haylen::content::Error> result) { downloaded = std::move(result); });
    ASSERT_TRUE(frameUntil([&downloaded] { return downloaded.has_value(); }));
    ASSERT_TRUE(downloaded->isOk()) << downloaded->getFailure().what();
    engine->getContent().apply();
    EXPECT_EQ(engine->getContent().getGeneration(), offered) << "An update that the app asks for plays in the same run.";
}

TEST_F(ContentManagerTest, AppliesTheInstalledUpdateAlsoOnceACheckFoundNewerContent) {
    Files update = game;
    update["content/data/config.json"] = test::TestFiles::bytes(R"({"level": 2})");
    publish(update);
    run(ship());
    engine->frame(1.0 / 60.0);
    std::optional<haylen::core::Result<void, haylen::content::Error>> downloaded;
    engine->getContent().download({}, [&downloaded](haylen::core::Result<void, haylen::content::Error> result) { downloaded = std::move(result); });
    ASSERT_TRUE(frameUntil([&downloaded] { return downloaded.has_value(); }));
    ASSERT_TRUE(downloaded->isOk()) << downloaded->getFailure().what();

    update["content/data/config.json"] = test::TestFiles::bytes(R"({"level": 3})");
    publish(update);
    std::optional<haylen::content::ContentManager::Update> found;
    engine->getContent().check([&found](const haylen::core::Result<std::optional<haylen::content::ContentManager::Update>, haylen::content::Error>& newer) { found = newer.getValue(); });
    ASSERT_TRUE(frameUntil([&found] { return found.has_value(); }));
    EXPECT_EQ(found->generation, 3U);
    EXPECT_EQ(engine->getContent().getStatus(), haylen::content::ContentManager::Status::Ready);

    engine->getContent().apply();
    EXPECT_EQ(engine->getContent().getGeneration(), 2U) << "The content of the third generation is not on the device.";
}

TEST_F(ContentManagerTest, PlaysTheContentItShipsWhenADownloadedUpdateCannotComeBack) {
    Files update = game;
    update["content/data/config.json"] = test::TestFiles::bytes(R"({"level": 2})");
    publish(update);
    run(ship());
    engine->frame(1.0 / 60.0);
    std::optional<haylen::core::Result<void, haylen::content::Error>> downloaded;
    engine->getContent().download({}, [&downloaded](haylen::core::Result<void, haylen::content::Error> result) { downloaded = std::move(result); });
    ASSERT_TRUE(frameUntil([&downloaded] { return downloaded.has_value(); }));
    stop();

    // The system cleared the downloads and the server is gone, so the update cannot come back.
    std::filesystem::remove_all(storeFolder.getPath() / "segments");
    setPacksStatus(404);
    run(ship());
    ASSERT_TRUE(frameUntil([this] { return hasStarted(); }));
    EXPECT_EQ(engine->getAssets().text("data/config.json"), R"({"level": 1})");
}

TEST_F(ContentManagerTest, TellsTheAppThatItPlaysEarlierContentWhenTheUpdateWasDamaged) {
    Files update = game;
    update["content/data/config.json"] = test::TestFiles::bytes(R"({"level": 2})");
    publish(update);
    run(ship());
    engine->frame(1.0 / 60.0);
    std::optional<haylen::core::Result<void, haylen::content::Error>> downloaded;
    engine->getContent().download({}, [&downloaded](haylen::core::Result<void, haylen::content::Error> result) { downloaded = std::move(result); });
    ASSERT_TRUE(frameUntil([&downloaded] { return downloaded.has_value(); }));
    stop();

    // The device lost the manifest of the update, so the app falls back to the content it ships and its main module hears why.
    for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(storeFolder.getPath() / "manifests")) {
        std::filesystem::remove(entry.path());
    }

    run(ship());
    ASSERT_TRUE(frameUntil([this] { return hasStarted(); }));
    engine->frame(1.0 / 60.0);
    EXPECT_EQ(engine->getContent().getGeneration(), 1U);
    EXPECT_FALSE(getGlobalText("recovered").empty());
}

TEST(ContentDevelopmentTest, KeepsTheFilesThatDownloadOffTheDeviceUntilSomethingBringsThem) {
    std::map<std::string, std::vector<std::uint8_t>> files;
    files.emplace("haylen.json", test::TestFiles::bytes(R"({"content": {"delivery": [{"match": "levels/**", "mode": "onDemand"}]}})"));
    files.emplace("source/main.lua", test::TestFiles::bytes("started = true"));
    files.emplace("content/levels/forest.json", test::TestFiles::bytes(R"({"trees": 12})"));
    files.emplace("content/data/config.json", test::TestFiles::bytes(R"({"level": 1})"));
    files.merge(test::ContentAppFixture::getForest());
    auto package = std::make_shared<haylen::io::MemoryPackage>("development", std::move(files), "https://example.com/apps/development");
    test::LuaFixture fixture({}, nullptr, {.wrapPackage = [&package](const std::shared_ptr<haylen::io::Package>&) { return package; }});
    haylen::core::Engine& engine = fixture.engine();
    engine.frame(1.0 / 60.0);

    haylen::content::ContentManager& content = engine.getContent();
    EXPECT_FALSE(content.isProtected());
    EXPECT_EQ(content.getGeneration(), 0U);
    EXPECT_TRUE(content.isLocal("data/config.json"));
    EXPECT_FALSE(content.isLocal("levels/forest.json"));
    EXPECT_THROW(static_cast<void>(*engine.getAssets().load<std::shared_ptr<const haylen::core::Json>>("json", "levels/forest.json")), std::runtime_error);
    EXPECT_THROW(content.check([](const haylen::core::Result<std::optional<haylen::content::ContentManager::Update>, haylen::content::Error>&) {}), std::logic_error);

    bool brought = false;
    content.acquire({"levels/forest.json"}, {}, [&brought](const haylen::core::Result<void, haylen::content::Error>& result) { brought = result.isOk(); });
    engine.frame(1.0 / 60.0);
    EXPECT_TRUE(brought);
    EXPECT_EQ(engine.getAssets().load<std::shared_ptr<const haylen::core::Json>>("json", "levels/forest.json")->at("trees"), 12);

    // The files that an asset names follow the same rule, although the folder of the app holds them.
    brought = false;
    content.acquire({"levels/forest.tmj"}, {}, [&brought](const haylen::core::Result<void, haylen::content::Error>& result) { brought = result.isOk(); });
    engine.frame(1.0 / 60.0);
    ASSERT_TRUE(brought);
    EXPECT_THROW(static_cast<void>(engine.getAssets().hold("tiled", "levels/forest.tmj")), haylen::assets::LoadError);

    const auto forest = engine.getAssets().holdAsync("tiled", "levels/forest.tmj", {});
    ASSERT_TRUE(fixture.frameUntil([&forest] { return forest.getState() != haylen::assets::LoadState::Loading; }));
    ASSERT_EQ(forest.getError(), nullptr) << forest.getError()->what();
    EXPECT_TRUE(content.isLocal("levels/trees.png"));
}

// Development plays the folder of the app with the delivery of a release, so languages that a rule delivers later hold the start until they are brought.
TEST(ContentDevelopmentTest, HoldsTheStartForTheLanguagesThatARuleDeliversLater) {
    std::map<std::string, std::vector<std::uint8_t>> files;
    files.emplace("haylen.json", test::TestFiles::bytes(R"({"localization": {"folder": "locale"}, "content": {"delivery": [{"match": "locale/**", "mode": "onDemand"}]}})"));
    files.emplace("source/main.lua", test::TestFiles::bytes("greeting = require('haylen.localization').text('menu.play')"));
    files.emplace("content/locale/en.json", test::TestFiles::bytes(R"({"menu": {"play": "Play"}})"));
    auto package = std::make_shared<haylen::io::MemoryPackage>("development", std::move(files), "https://example.com/apps/development");
    test::LuaFixture fixture({}, nullptr, {.wrapPackage = [&package](const std::shared_ptr<haylen::io::Package>&) { return package; }});
    haylen::core::Engine& engine = fixture.engine();

    EXPECT_TRUE(engine.getStartHolds().isHeld());
    engine.frame(1.0 / 60.0);
    engine.frame(1.0 / 60.0);
    lua_State* L = engine.getService<lua::ScriptPlugin>().getState();
    lua_getglobal(L, "greeting");
    EXPECT_STREQ(lua_tostring(L, -1), "Play");
    lua_pop(L, 1);
}

} // namespace haylen::lua::content
