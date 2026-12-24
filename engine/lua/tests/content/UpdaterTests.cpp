#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <list>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "content/BytecodeCompiler.hpp"
#include "content/ChannelPublisher.hpp"
#include "content/Downloader.hpp"
#include "content/FolderStoreFiles.hpp"
#include "content/HttpTransport.hpp"
#include "content/PublicationLayout.hpp"
#include "content/ReleasePackage.hpp"
#include "content/Updater.hpp"
#include "content/format/PartialRecord.hpp"
#include "content/format/ShardHeader.hpp"
#include "content/format/ShardReference.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/lua/Application.hpp"
#include "support/BrowserStoreFiles.hpp"
#include "support/CatalogFiles.hpp"
#include "support/ContentServer.hpp"
#include "support/CrashingStoreFiles.hpp"
#include "support/GatedManifestStoreFiles.hpp"
#include "support/GatedStoreFiles.hpp"
#include "support/LimitedStoreFiles.hpp"
#include "support/QuotaStoreFiles.hpp"
#include "support/ReleaseFixture.hpp"
#include "support/ServiceKeyProvider.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestFiles.hpp"
#include "varn/runtime/Scheduler.h"

namespace haylen::lua::content {

// The update of the content of an app from the channel of a publication tree that a local server serves, as an installed app goes through it: checks, downloads that stop and resume, the switch to the new content at the next start, and the fallbacks when a download or the content on the device is damaged.
class UpdaterTest : public ::testing::Test {
  protected:
    using Outcome = haylen::core::Result<void, haylen::content::Error>;
    using Checked = haylen::core::Result<std::optional<haylen::content::UpdateOffer>, haylen::content::Error>;

    using Files = std::map<std::string, std::vector<std::uint8_t>>;

    static constexpr std::size_t kMegabyte = 1024 * 1024;

    // An installed app: its release with the local store of its downloads and the parts that update it.
    struct Client {
        Client(UpdaterTest& test, std::unique_ptr<haylen::content::StoreFiles> storeFiles, std::shared_ptr<const haylen::content::KeyRing> keys = nullptr, std::shared_ptr<const haylen::content::KeyProvider> provider = nullptr, std::shared_ptr<const haylen::io::Package> releaseFiles = nullptr) : jobs(test.jobSystems.emplace_back([](const std::string& error) { ADD_FAILURE() << error; })), transport(jobs.getScheduler()) {
            const haylen::content::VerifyingKey trusted = test.release.getSigningKey().getVerifyingKey();
            auto recordStore = std::make_shared<haylen::content::LocalStore>(std::move(storeFiles), test.release.getCompatibility().application, test::ReleaseFixture::kAppBuild);
            package = std::make_shared<haylen::content::ReleasePackage>(releaseFiles ? std::move(releaseFiles) : test.release.getFiles(), keys ? std::move(keys) : test.release.getKeys(), std::span(&trusted, 1), test.release.getCompatibility(), std::move(recordStore), std::move(provider));
            downloader = std::make_unique<haylen::content::Downloader>(jobs, transport, package->getStore());
            settings.updates = haylen::core::AppConfig::Content::Updates{.baseUrl = test.server.getUrl()};
            updater = std::make_unique<haylen::content::Updater>(package, jobs, transport, *downloader, settings);
        }

        haylen::core::AppConfig::Content settings;
        std::shared_ptr<haylen::content::ReleasePackage> package;
        haylen::core::JobSystem& jobs;
        haylen::content::HttpTransport transport;
        std::unique_ptr<haylen::content::Downloader> downloader;
        std::unique_ptr<haylen::content::Updater> updater;
    };

    // The files of a release whose shard files go away once the release opened, as a pack folder that the system removes between the check that a file exists and its opening.
    class VanishingShards final : public haylen::io::Package {
      public:
        explicit VanishingShards(std::shared_ptr<const haylen::io::Package> innerPackage) : inner(std::move(innerPackage)) {}

        [[nodiscard]] std::string_view getName() const noexcept override {
            return inner->getName();
        }
        [[nodiscard]] bool exists(std::string_view path) const override {
            return inner->exists(path);
        }
        [[nodiscard]] std::uint64_t getFileSize(std::string_view path) const override {
            return inner->getFileSize(path);
        }
        [[nodiscard]] std::unique_ptr<haylen::io::PackageReader> openReader(std::string_view path) const override {
            if (path.ends_with(haylen::content::ShardReference::kExtension)) {
                throw std::runtime_error("The package file \"" + std::string(path) + "\" could not be opened.");
            }

            return inner->openReader(path);
        }
        [[nodiscard]] std::vector<std::string> list(std::string_view directory) const override {
            return inner->list(directory);
        }

      private:
        std::shared_ptr<const haylen::io::Package> inner;
    };

    UpdaterTest() {
        game = makeGame();
        release.build(haylen::io::MemoryPackage("source", game));
    }

    [[nodiscard]] static Files makeGame() {
        Files files;
        files.emplace("haylen.json", test::TestFiles::bytes(R"({"name": "Updates", "identifier": "com.haylen.app.tests"})"));
        files.emplace("source/main.lua", test::TestFiles::bytes("return 1"));
        files.emplace("content/data/config.json", test::TestFiles::bytes(R"({"level": 1})"));
        files.emplace("content/music/theme.ogg", test::TestFiles::randomBytes(3 * kMegabyte, 11));
        files.emplace("content/images/hero.png", test::TestFiles::randomBytes(200 * 1024, 12));
        return files;
    }

    tools::content::ChannelPublisher::Publication publish(const Files& files, std::uint64_t appBuild = test::ReleaseFixture::kAppBuild) const {
        return publish(files, release.getKeys(), release.getContentKeyId(), appBuild);
    }

    tools::content::ChannelPublisher::Publication publish(const Files& files, std::shared_ptr<const haylen::content::KeyRing> keys, const haylen::content::Digest& keyId, std::uint64_t appBuild = test::ReleaseFixture::kAppBuild) const {
        const tools::content::ChannelPublisher publisher(std::move(keys), keyId, release.getSharedSigningKey());
        return publisher.publish(haylen::io::MemoryPackage("source", files), tree.getPath(), {.profile = std::string(test::ReleaseFixture::kProfile), .appBuild = appBuild, .channel = "stable", .release = release.getFolder()});
    }

    [[nodiscard]] Files makeUpdate(int level) const {
        Files files = game;
        files["content/data/config.json"] = test::TestFiles::bytes(R"({"level": )" + std::to_string(level) + "}");
        files["content/maps/level.tmj"] = test::TestFiles::randomBytes(100 * 1024, static_cast<std::uint64_t>(level));
        return files;
    }

    // Polls the event loop of every client the way the engine does once per frame, until the condition holds.
    bool pumpUntil(const std::function<bool()>& condition, std::chrono::milliseconds timeout = std::chrono::seconds(10)) {
        const auto deadline = std::chrono::steady_clock::now() + timeout;
        while (!condition()) {
            if (std::chrono::steady_clock::now() > deadline) {
                return false;
            }

            for (haylen::core::JobSystem& jobs : jobSystems) {
                jobs.getScheduler().poll();
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        return true;
    }

    [[nodiscard]] std::unique_ptr<Client> connect(std::shared_ptr<const haylen::content::KeyRing> keys = nullptr, std::shared_ptr<const haylen::content::KeyProvider> provider = nullptr) {
        return std::make_unique<Client>(*this, std::make_unique<haylen::content::FolderStoreFiles>(store.getPath()), std::move(keys), std::move(provider));
    }

    Checked check(Client& client) {
        std::optional<Checked> result;
        client.updater->check([&result](Checked offer) { result.emplace(std::move(offer)); });
        if (!pumpUntil([&result] { return result.has_value(); })) {
            throw std::runtime_error("The check for an update never answered.");
        }

        return std::move(*result);
    }

    haylen::content::Updater::Collection collect(Client& client) {
        std::optional<haylen::content::Updater::Collection> collection;
        // clang-format off
        client.updater->collect([&collection](const haylen::core::Result<haylen::content::Updater::Collection, haylen::content::Error>& collected) {
            ASSERT_TRUE(collected.isOk()) << collected.getFailure().what();
            collection = collected.getValue();
        });
        // clang-format on
        if (!pumpUntil([&collection] { return collection.has_value(); })) {
            throw std::runtime_error("The collection of the store never ended.");
        }

        return *collection;
    }

    haylen::content::UpdateOffer requireOffer(Client& client) {
        Checked offer = check(client);
        if (!offer.isOk()) {
            throw std::runtime_error(std::string("The check for an update failed. ") + offer.getFailure().what());
        }

        if (!offer.getValue()) {
            throw std::runtime_error("The check found no update.");
        }

        return *std::move(offer).getValue();
    }

    Outcome install(Client& client, const haylen::content::UpdateOffer& offer) {
        std::optional<Outcome> result;
        client.updater->install(offer, {}, [&result](Outcome outcome) { result.emplace(std::move(outcome)); });
        if (!pumpUntil([&result] { return result.has_value(); }, std::chrono::seconds(20))) {
            throw std::runtime_error("The install of the update never ended.");
        }

        return std::move(*result);
    }

    // Stops the install of the update in the middle of one of its records, whose first bytes stay in the staging folder of the store, and returns the file that holds them.
    std::filesystem::path stageStoppedRecord() {
        server.dropAfter(1500 * 1024, 1);
        const std::unique_ptr<Client> client = connect();
        if (install(*client, requireOffer(*client)).isOk()) {
            throw std::runtime_error("The install that the server stops in the middle succeeded.");
        }

        const std::filesystem::path staging = store.getPath() / "staging";
        std::filesystem::path staged;
        // clang-format off
        const bool kept = pumpUntil([&staging, &staged] {
            if (!std::filesystem::exists(staging) || std::filesystem::is_empty(staging)) {
                return false;
            }

            staged = std::filesystem::directory_iterator(staging)->path();
            return readStaged(staged).has_value();
        });
        // clang-format on
        if (!kept) {
            throw std::runtime_error("The install that stopped kept no record in the staging folder.");
        }

        return staged;
    }

    // Reads the record that a staged file holds, or nothing while the store has not written a whole start of it.
    [[nodiscard]] static std::optional<haylen::content::PartialRecord> readStaged(const std::filesystem::path& file) {
        try {
            return haylen::content::PartialRecord::parse(test::TestFiles::read(file));
        } catch (const haylen::content::Error&) {
            return std::nullopt;
        }
    }

    static void writeStaged(const std::filesystem::path& file, const haylen::content::PartialRecord& partial) {
        test::TestFiles::write(file, partial.write());
    }

    [[nodiscard]] static std::string readText(const haylen::io::Package& package, std::string_view path) {
        const std::vector<std::uint8_t> bytes = package.read(path);
        return {bytes.begin(), bytes.end()};
    }

    test::ReleaseFixture release{std::make_shared<lua::content::BytecodeCompiler>()};
    Files game;
    test::TemporaryDirectory tree;
    test::TemporaryDirectory store;
    test::ContentServer server{tree.getPath()};

    // The job systems of the clients outlive the clients, as the one of an engine outlives the services that post through it, so a job that a client left running when it went away still finds the job system it posts through.
    std::list<haylen::core::JobSystem> jobSystems;
};

TEST_F(UpdaterTest, InstallsAnUpdateThatPlaysFromTheNextStart) {
    publish(makeUpdate(2));
    {
        const std::unique_ptr<Client> client = connect();
        const haylen::content::UpdateOffer offer = requireOffer(*client);
        EXPECT_EQ(offer.generation, 1U);
        server.clearExchanges();
        ASSERT_TRUE(install(*client, offer).isOk());

        // The content plays as it was until the app starts again.
        EXPECT_EQ(readText(*client->package, "content/data/config.json"), R"({"level": 1})");
        EXPECT_EQ(client->package->getStore()->getState().active, offer.content->manifest->getId());
    }

    const std::unique_ptr<Client> client = connect();
    EXPECT_EQ(readText(*client->package, "content/data/config.json"), R"({"level": 2})");
    EXPECT_EQ(client->package->read("content/maps/level.tmj"), makeUpdate(2).at("content/maps/level.tmj"));
    EXPECT_EQ(client->package->read("content/music/theme.ogg"), game.at("content/music/theme.ogg"));
    EXPECT_FALSE(client->package->takeRecovery());

    const Checked offer = check(*client);
    ASSERT_TRUE(offer.isOk()) << offer.getFailure().what();
    EXPECT_FALSE(offer.getValue().has_value());
}

// A server that answers every range with the whole file, as a content delivery network does with a shard that it has not cached yet, still installs an update, and each shard downloads once, since the store keeps every record of a whole shard.
TEST_F(UpdaterTest, InstallsFromAServerThatAnswersRangesWithWholeShards) {
    publish(makeUpdate(2));
    server.setIgnoresRanges(true);
    {
        const std::unique_ptr<Client> client = connect();
        const haylen::content::UpdateOffer offer = requireOffer(*client);
        server.clearExchanges();
        ASSERT_TRUE(install(*client, offer).isOk());

        std::map<std::string, int> shardRequests;
        for (const test::ContentServer::Exchange& exchange : server.getExchanges()) {
            if (exchange.path.ends_with(".hpak")) {
                ++shardRequests[exchange.path];
            }
        }

        EXPECT_FALSE(shardRequests.empty());
        for (const auto& [path, count] : shardRequests) {
            EXPECT_EQ(count, 1) << path;
        }
    }

    const std::unique_ptr<Client> client = connect();
    EXPECT_EQ(readText(*client->package, "content/data/config.json"), R"({"level": 2})");
    EXPECT_EQ(client->package->read("content/maps/level.tmj"), makeUpdate(2).at("content/maps/level.tmj"));
}

// An online game hands out the key of an update from its service, so the app plays the content it has until the service gives the key, and the update installs once it does.
TEST_F(UpdaterTest, AsksTheKeyProviderForTheKeyOfAnUpdate) {
    const haylen::content::KeyProvider::Key rotatedKey = test::ReleaseFixture::makeKey(2);
    auto rotated = std::make_shared<haylen::content::KeyRing>(*release.getKeys());
    const haylen::content::Digest rotatedId = rotated->add(rotatedKey);
    publish(makeUpdate(2), rotated, rotatedId);
    {
        const auto service = std::make_shared<test::ServiceKeyProvider>();
        const std::unique_ptr<Client> client = connect(release.getKeys(), service);
        const Checked outcome = check(*client);
        ASSERT_FALSE(outcome.isOk());
        EXPECT_EQ(outcome.getFailure().getCode(), haylen::content::Error::Code::KeyUnavailable) << outcome.getFailure().what();
        EXPECT_EQ(outcome.getFailure().getDetails().keyId, rotatedId.toHex());
        EXPECT_EQ(service->getRequests(), 1);
        EXPECT_EQ(readText(*client->package, "content/data/config.json"), R"({"level": 1})");

        service->allow(rotatedKey);
        const haylen::content::UpdateOffer offer = requireOffer(*client);
        EXPECT_EQ(service->getRequests(), 2);
        ASSERT_TRUE(install(*client, offer).isOk());
    }

    // A start at which the provider does not hold the key yet plays the content before and keeps the update for a later start.
    {
        const std::unique_ptr<Client> client = connect(release.getKeys(), std::make_shared<test::ServiceKeyProvider>());
        EXPECT_EQ(readText(*client->package, "content/data/config.json"), R"({"level": 1})");
        EXPECT_FALSE(client->package->takeRecovery());
        EXPECT_FALSE(client->package->getStore()->getState().active.isZero());
    }

    const std::unique_ptr<Client> client = connect(rotated);
    EXPECT_EQ(readText(*client->package, "content/data/config.json"), R"({"level": 2})");
}

// A slow sign-in answers for the key of an update after the player left the game, whose jobs are gone by then. The answer changes nothing, and the next start takes the key that the provider holds now.
TEST_F(UpdaterTest, TakesTheKeyOfAnUpdateThatArrivesOnceTheAppEnded) {
    const haylen::content::KeyProvider::Key rotatedKey = test::ReleaseFixture::makeKey(2);
    auto rotated = std::make_shared<haylen::content::KeyRing>(*release.getKeys());
    publish(makeUpdate(2), rotated, rotated->add(rotatedKey));

    auto service = std::make_shared<test::ServiceKeyProvider>();
    service->allow(rotatedKey);
    service->holdAnswers();
    std::unique_ptr<Client> ended = connect(release.getKeys(), service);
    ended->updater->check([](const Checked&) { ADD_FAILURE() << "An updater that is gone never answers."; });
    ASSERT_TRUE(pumpUntil([&service] { return service->getRequests() == 1; }));
    ended.reset();
    jobSystems.clear();

    service->releaseAnswers();
    ASSERT_TRUE(pumpUntil([&service] { return !service->getKeyIds().empty(); }));

    // An app opens its release with every key that its providers hold.
    auto held = std::make_shared<haylen::content::KeyRing>(*release.getKeys());
    for (const haylen::content::KeyProvider::KeyId& id : service->getKeyIds()) {
        haylen::content::KeyProvider::Key key{};
        ASSERT_TRUE(service->getKey(id, key));
        held->add(key);
    }

    const std::unique_ptr<Client> client = connect(held, service);
    static_cast<void>(requireOffer(*client));
    EXPECT_EQ(service->getRequests(), 1);
}

// A connection that drops while the manifest of an update downloads leaves the content as it was, and the next check finds the update again.
TEST_F(UpdaterTest, KeepsTheContentWhenTheDownloadOfTheManifestStops) {
    publish(makeUpdate(2));
    const std::unique_ptr<Client> client = connect();
    server.dropAfter(256);
    const Checked outcome = check(*client);
    EXPECT_FALSE(outcome.isOk());
    EXPECT_TRUE(client->package->getStore()->getState().pending.isZero());
    EXPECT_TRUE(client->package->getStore()->getState().active.isZero());

    const haylen::content::UpdateOffer again = requireOffer(*client);
    ASSERT_TRUE(install(*client, again).isOk());
}

// An app that stops while it checks for an update leaves the store as it was, and the next start finds the update again. The server holds its answers, so the app stops in the middle of its check however fast the machine is.
TEST_F(UpdaterTest, LeavesTheStoreAsItWasWhenTheAppStopsWhileItChecks) {
    publish(makeUpdate(2));
    {
        std::unique_ptr<Client> client = connect();
        server.setStalls(true);
        client->updater->check([](const Checked&) { ADD_FAILURE() << "An updater that is gone never answers."; });
        ASSERT_TRUE(pumpUntil([this] { return server.getAnswering() > 0; }));
        client.reset();
        server.setStalls(false);
        static_cast<void>(pumpUntil([] { return false; }, std::chrono::milliseconds(200)));
    }

    const std::unique_ptr<Client> client = connect();
    EXPECT_TRUE(client->package->getStore()->getState().pending.isZero());
    EXPECT_TRUE(client->package->getStore()->getState().active.isZero());
    static_cast<void>(requireOffer(*client));
}

// A loss of power while the new content becomes active tears the state that names it, so the next start plays the content before it and installs the update again from the records that reached the disk.
TEST_F(UpdaterTest, KeepsTheContentWhenThePowerFailsAsTheUpdateBecomesActive) {
    publish(makeUpdate(2));
    {
        auto files = std::make_unique<test::CrashingStoreFiles>(store.getPath());
        test::CrashingStoreFiles& crashing = *files;
        const auto client = std::make_unique<Client>(*this, std::move(files));
        const haylen::content::UpdateOffer offer = requireOffer(*client);

        // The install writes the state twice: once to mark the update pending and once to make it active.
        crashing.crashOnWrite("state-", 1);
        EXPECT_FALSE(install(*client, offer).isOk());
        EXPECT_TRUE(crashing.hasCrashed());
    }
    {
        const std::unique_ptr<Client> client = connect();
        EXPECT_EQ(readText(*client->package, "content/data/config.json"), R"({"level": 1})");
        EXPECT_TRUE(client->package->getStore()->getState().active.isZero());
        const haylen::content::UpdateOffer offer = requireOffer(*client);
        EXPECT_EQ(offer.downloadBytes, 0U) << "The records that reached the disk before the loss of power stay.";
        server.clearExchanges();
        ASSERT_TRUE(install(*client, offer).isOk());
        EXPECT_EQ(server.getSentBytes(), 0U);
    }

    const std::unique_ptr<Client> client = connect();
    EXPECT_EQ(readText(*client->package, "content/data/config.json"), R"({"level": 2})");
}

// The install names its manifest as pending before the records arrive and as active once they did, so the manifest that the state names is never written again, and a loss of power at that moment leaves it whole.
TEST_F(UpdaterTest, NeverWritesAgainTheManifestThatTheStateNames) {
    publish(makeUpdate(2));
    {
        auto files = std::make_unique<test::CrashingStoreFiles>(store.getPath());
        test::CrashingStoreFiles& crashing = *files;
        const auto client = std::make_unique<Client>(*this, std::move(files));
        const haylen::content::UpdateOffer offer = requireOffer(*client);

        crashing.crashOnWrite("manifests/", 1);
        ASSERT_TRUE(install(*client, offer).isOk());
        EXPECT_FALSE(crashing.hasCrashed());
    }

    const std::unique_ptr<Client> client = connect();
    EXPECT_FALSE(client->package->takeRecovery());
    EXPECT_EQ(readText(*client->package, "content/data/config.json"), R"({"level": 2})");
}

// A store of the web lets go of the records of a large download past its budget, so a download that a load waits for reads its records in again before it ends, while a download that only keeps content on the device, such as a prefetch, reads nothing in.
TEST_F(UpdaterTest, ReadsInTheRecordsOfADownloadThatALoadWaitsFor) {
    publish(makeUpdate(2));

    for (const haylen::content::Downloader::Use use : {haylen::content::Downloader::Use::Keep, haylen::content::Downloader::Use::Read}) {
        const test::TemporaryDirectory folder;
        auto files = std::make_unique<test::BrowserStoreFiles>(folder.getPath());
        test::BrowserStoreFiles& browser = *files;
        browser.dropAppended();
        const auto client = std::make_unique<Client>(*this, std::move(files));
        const haylen::content::UpdateOffer offer = requireOffer(*client);
        std::optional<Outcome> fetched;
        // clang-format off
        client->downloader->fetch(offer.content->shards, offer.missing, [&client](const haylen::content::ShardReference& pack) { return client->updater->locate(pack); }, {
            .onProgress = {},
            .onComplete = [&fetched](Outcome result) { fetched.emplace(std::move(result)); },
        }, haylen::content::Downloader::Priority::Foreground, use);
        // clang-format on
        ASSERT_TRUE(pumpUntil([&fetched] { return fetched.has_value(); }));
        ASSERT_TRUE(fetched->isOk()) << fetched->getFailure().what();

        const bool reads = use == haylen::content::Downloader::Use::Read;
        EXPECT_EQ(browser.getLoadedCount(), reads ? offer.missing.size() : 0U);
        std::vector<std::uint8_t> scratch;
        std::vector<std::uint8_t> plain;
        for (const haylen::content::Catalog::Chunk& chunk : offer.missing) {
            if (reads) {
                EXPECT_NO_THROW(offer.content->shards->readChunk(chunk, scratch, plain));
            } else {
                EXPECT_THROW(offer.content->shards->readChunk(chunk, scratch, plain), haylen::content::Error);
            }
        }

        // Keeping content that the store holds already reads nothing in and downloads nothing.
        std::optional<Outcome> kept;
        server.clearExchanges();
        client->downloader->fetch(offer.content->shards, offer.missing, [&client](const haylen::content::ShardReference& pack) { return client->updater->locate(pack); }, {.onComplete = [&kept](Outcome result) { kept.emplace(std::move(result)); }});
        ASSERT_TRUE(pumpUntil([&kept] { return kept.has_value(); }));
        EXPECT_EQ(server.getSentBytes(), 0U);
        EXPECT_EQ(browser.getLoadedCount(), reads ? offer.missing.size() : 0U);
    }
}

// A store of the web writes through a worker that may fall behind the network, so downloads hold their next transfers while it holds too much that it has not written, and go on once it wrote it.
TEST_F(UpdaterTest, HoldsTransfersWhileTheStoreFallsBehind) {
    publish(makeUpdate(2));
    auto files = std::make_unique<test::BrowserStoreFiles>(store.getPath());
    test::BrowserStoreFiles& browser = *files;
    const auto client = std::make_unique<Client>(*this, std::move(files));
    const haylen::content::UpdateOffer offer = requireOffer(*client);
    browser.setUnwrittenBytes(haylen::content::Downloader::kMaximumHeldBytes + 1);
    server.clearExchanges();

    std::optional<Outcome> fetched;
    // clang-format off
    client->downloader->fetch(offer.content->shards, offer.missing, [&client](const haylen::content::ShardReference& pack) { return client->updater->locate(pack); }, {
        .onProgress = {},
        .onComplete = [&fetched](Outcome result) { fetched.emplace(std::move(result)); },
    });
    static_cast<void>(pumpUntil([&client] {
        client->downloader->update();
        return false;
    }, std::chrono::milliseconds(300)));
    // clang-format on
    EXPECT_FALSE(fetched);
    EXPECT_LT(server.getSentBytes(), offer.downloadBytes / 8) << "Only the shard indexes download while the store falls behind, and no record.";

    browser.setUnwrittenBytes(0);
    // clang-format off
    ASSERT_TRUE(pumpUntil([&client, &fetched] {
        client->downloader->update();
        return fetched.has_value();
    }));
    // clang-format on
    EXPECT_TRUE(fetched->isOk()) << fetched->getFailure().what();
}

TEST_F(UpdaterTest, DownloadsOnlyWhatChanged) {
    publish(makeUpdate(2));
    const std::unique_ptr<Client> client = connect();
    const haylen::content::UpdateOffer offer = requireOffer(*client);

    EXPECT_LT(offer.downloadBytes, 200U * 1024U) << "The unchanged music and image come from the shards that ship with the app.";
    EXPECT_GT(offer.reusedBytes, 3U * kMegabyte) << "The offer reuses the bytes of the unchanged music and image.";
    server.clearExchanges();
    ASSERT_TRUE(install(*client, offer).isOk());
    EXPECT_LT(server.getSentBytes(), 300U * 1024U);

    EXPECT_GE(server.getSentBytes(), offer.downloadBytes);
}

// An updater that goes away while its install downloads lets go of the download, whose end never reaches it.
TEST_F(UpdaterTest, LetsGoOfTheDownloadOfAnInstallWhenItGoesAway) {
    publish(makeUpdate(2));
    const std::unique_ptr<Client> client = connect();
    const haylen::content::UpdateOffer offer = requireOffer(*client);

    server.setStalls(true);
    client->updater->install(offer, {}, [](const Outcome&) { ADD_FAILURE() << "An updater that is gone never answers."; });
    ASSERT_TRUE(pumpUntil([this] { return server.getAnswering() > 0; }));
    client->updater.reset();
    server.setStalls(false);
    static_cast<void>(pumpUntil([] { return false; }, std::chrono::milliseconds(500)));
}

// A shard file of the release that cannot be read while the updater measures an offer ends the check with an error instead of leaving it waiting forever.
TEST_F(UpdaterTest, AnswersACheckWhoseReleaseFilesCannotBeRead) {
    publish(makeUpdate(2));
    const auto client = std::make_unique<Client>(*this, std::make_unique<haylen::content::FolderStoreFiles>(store.getPath()), nullptr, nullptr, std::make_shared<VanishingShards>(release.getFiles()));

    const Checked outcome = check(*client);
    ASSERT_FALSE(outcome.isOk());
    EXPECT_EQ(outcome.getFailure().getCode(), haylen::content::Error::Code::CacheCorrupt);
    EXPECT_NE(std::string(outcome.getFailure().what()).find("could not be opened"), std::string::npos) << outcome.getFailure().what();
}

TEST_F(UpdaterTest, RefusesAChannelThatGoesBack) {
    publish(makeUpdate(2));
    const std::filesystem::path channel = tree.getPath() / haylen::content::PublicationLayout::getChannelPath("stable");
    const std::filesystem::path older = store.getPath().parent_path() / (store.getPath().filename().string() + "-channel");
    std::filesystem::copy_file(channel, older);
    publish(makeUpdate(3));

    const std::unique_ptr<Client> client = connect();
    ASSERT_TRUE(install(*client, requireOffer(*client)).isOk());
    std::filesystem::copy_file(older, channel, std::filesystem::copy_options::overwrite_existing);
    std::filesystem::remove(older);

    const Checked outcome = check(*client);
    ASSERT_FALSE(outcome.isOk());
    EXPECT_EQ(outcome.getFailure().getCode(), haylen::content::Error::Code::ManifestRollbackRejected);
}

TEST_F(UpdaterTest, RefusesContentForLaterBuildsOfTheApp) {
    publish(makeUpdate(2), test::ReleaseFixture::kAppBuild + 1);
    const std::unique_ptr<Client> client = connect();

    const Checked outcome = check(*client);
    ASSERT_FALSE(outcome.isOk());
    EXPECT_EQ(outcome.getFailure().getCode(), haylen::content::Error::Code::ManifestIncompatible);
    EXPECT_EQ(outcome.getFailure().getDetails().manifestId.size(), haylen::content::Digest::kSize * 2) << "The failure names the manifest it refused.";
    EXPECT_EQ(outcome.getFailure().getDetails().platform, test::ReleaseFixture::kProfile);
}

TEST_F(UpdaterTest, KeepsTheContentWhenTheDeviceLacksRoom) {
    publish(makeUpdate(2));
    const auto client = std::make_unique<Client>(*this, std::make_unique<test::LimitedStoreFiles>(store.getPath(), 10 * kMegabyte));
    const Outcome outcome = install(*client, requireOffer(*client));

    ASSERT_FALSE(outcome.isOk());
    EXPECT_EQ(outcome.getFailure().getCode(), haylen::content::Error::Code::InsufficientStorage);
    EXPECT_TRUE(outcome.getFailure().isRetryable());
    EXPECT_GT(outcome.getFailure().getDetails().requiredBytes, outcome.getFailure().getDetails().availableBytes);
    EXPECT_EQ(outcome.getFailure().getDetails().availableBytes, 10 * kMegabyte);
    EXPECT_EQ(outcome.getFailure().getDetails().manifestId.size(), haylen::content::Digest::kSize * 2) << "The failure names the manifest of the install.";
    EXPECT_TRUE(client->package->getStore()->getState().active.isZero());
}

// A browser that refuses a record past its quota, after its estimate promised room, leaves the content as it was and reports the code that tells the app to free storage.
TEST_F(UpdaterTest, KeepsTheContentWhenTheBrowserRunsOutOfQuota) {
    Files update = makeUpdate(2);
    update["content/maps/world.bin"] = test::TestFiles::randomBytes(3 * kMegabyte, 22);
    publish(update);
    const auto client = std::make_unique<Client>(*this, std::make_unique<test::QuotaStoreFiles>(store.getPath(), kMegabyte));
    const Outcome outcome = install(*client, requireOffer(*client));

    ASSERT_FALSE(outcome.isOk());
    EXPECT_EQ(outcome.getFailure().getCode(), haylen::content::Error::Code::QuotaExceeded);
    EXPECT_EQ(haylen::content::Error::getCodeName(outcome.getFailure().getCode()), "quotaExceeded");
    EXPECT_TRUE(outcome.getFailure().isRetryable());
    EXPECT_TRUE(client->package->getStore()->getState().active.isZero());
}

TEST_F(UpdaterTest, ResumesAnUpdateThatStoppedAndCommitsOnlyOnceItIsWhole) {
    // A large new file spans several records, and the connection drops in the middle of one of them.
    Files update = makeUpdate(2);
    update["content/maps/world.bin"] = test::TestFiles::randomBytes(6 * kMegabyte, 21);
    publish(update);
    std::uint64_t whole = 0;
    {
        const std::unique_ptr<Client> probe = connect();
        whole = requireOffer(*probe).downloadBytes;
    }

    server.dropAfter(1500 * 1024, 1);
    {
        const std::unique_ptr<Client> client = connect();
        const Outcome outcome = install(*client, requireOffer(*client));
        ASSERT_FALSE(outcome.isOk());
        EXPECT_TRUE(outcome.getFailure().isRetryable()) << static_cast<int>(outcome.getFailure().getCode()) << " " << outcome.getFailure().what();
        EXPECT_TRUE(client->package->getStore()->getState().active.isZero());
        const std::filesystem::path staging = store.getPath() / "staging";
        EXPECT_TRUE(pumpUntil([&staging] { return std::filesystem::exists(staging) && !std::filesystem::is_empty(staging); })) << "The record that stopped keeps its first bytes.";
    }

    // The app starts again with the content it had and collects what no content uses, which keeps the records of the install that stopped, and the next attempt downloads only what is missing, from the middle of the record that stopped.
    server.clearExchanges();
    const std::unique_ptr<Client> client = connect();
    EXPECT_EQ(collect(*client).removedRecords, 0U);
    EXPECT_EQ(readText(*client->package, "content/data/config.json"), R"({"level": 1})");
    const haylen::content::UpdateOffer offer = requireOffer(*client);
    EXPECT_LT(offer.downloadBytes, whole);
    ASSERT_TRUE(install(*client, offer).isOk());
    EXPECT_GE(client->downloader->getStatistics().resumedRecords, 1U);
    EXPECT_LT(server.getSentBytes(), whole);

    const std::unique_ptr<Client> restarted = connect();
    EXPECT_EQ(restarted->package->read("content/maps/world.bin"), update.at("content/maps/world.bin"));
}

// Staged bytes that the device damaged fail the checks of their record once it arrives, so the record downloads once more, whole, and the install that resumes it succeeds.
TEST_F(UpdaterTest, DownloadsARecordWholeWhenItsStagedBytesAreDamaged) {
    Files update = makeUpdate(2);
    update["content/maps/world.bin"] = test::TestFiles::randomBytes(6 * kMegabyte, 21);
    publish(update);
    const std::filesystem::path staged = stageStoppedRecord();
    std::optional<haylen::content::PartialRecord> partial = readStaged(staged);
    ASSERT_TRUE(partial);
    partial->bytes[partial->bytes.size() / 2] ^= 1U;
    writeStaged(staged, *partial);

    {
        const std::unique_ptr<Client> client = connect();
        const Outcome outcome = install(*client, requireOffer(*client));
        EXPECT_TRUE(outcome.isOk()) << outcome.getFailure().what();
        EXPECT_GE(client->downloader->getStatistics().resumedRecords, 1U);
    }
    const std::unique_ptr<Client> restarted = connect();
    EXPECT_EQ(restarted->package->read("content/maps/world.bin"), update.at("content/maps/world.bin"));
}

// A staged start that is longer than the record that the index of its shard describes is damaged, so it goes before any request and the record downloads whole.
TEST_F(UpdaterTest, DiscardsAStagedStartThatDoesNotMatchItsRecord) {
    Files update = makeUpdate(2);
    update["content/maps/world.bin"] = test::TestFiles::randomBytes(6 * kMegabyte, 21);
    publish(update);
    const std::filesystem::path staged = stageStoppedRecord();
    std::optional<haylen::content::PartialRecord> partial = readStaged(staged);
    ASSERT_TRUE(partial);
    const std::vector<std::uint8_t> beyond = test::TestFiles::randomBytes(static_cast<std::size_t>(partial->recordSize) - partial->bytes.size() + 1000, 22);
    partial->bytes.insert(partial->bytes.end(), beyond.begin(), beyond.end());
    partial->recordSize += 2000;
    writeStaged(staged, *partial);

    {
        const std::unique_ptr<Client> client = connect();
        const Outcome outcome = install(*client, requireOffer(*client));
        EXPECT_TRUE(outcome.isOk()) << outcome.getFailure().what();
        EXPECT_EQ(client->downloader->getStatistics().resumedRecords, 0U);
        EXPECT_TRUE(pumpUntil([&staged] { return !std::filesystem::exists(staged); }));
    }
    const std::unique_ptr<Client> restarted = connect();
    EXPECT_EQ(restarted->package->read("content/maps/world.bin"), update.at("content/maps/world.bin"));
}

// The records that arrived before a download stopped are still checked and written when the install reports the failure, so the attempt after it, even in an app that starts again at once, downloads none of them again.
TEST_F(UpdaterTest, ReportsADownloadThatStoppedOnceTheRecordsThatArrivedAreOnTheDevice) {
    Files update = makeUpdate(2);
    update["content/maps/world.bin"] = test::TestFiles::randomBytes(6 * kMegabyte, 21);
    publish(update);
    std::uint64_t whole = 0;
    {
        auto files = std::make_unique<test::GatedStoreFiles>(store.getPath());
        test::GatedStoreFiles& gate = *files;
        const auto client = std::make_unique<Client>(*this, std::move(files));
        const haylen::content::UpdateOffer offer = requireOffer(*client);
        whole = offer.downloadBytes;

        gate.close();
        server.dropAfter(1500 * 1024, 1);
        std::optional<Outcome> result;
        client->updater->install(offer, {}, [&result](Outcome outcome) { result.emplace(std::move(outcome)); });
        // clang-format off
        ASSERT_TRUE(pumpUntil([this, &gate] {
            const std::vector<test::ContentServer::Exchange> exchanges = server.getExchanges();
            return gate.isHolding() && std::ranges::any_of(exchanges, [](const test::ContentServer::Exchange& exchange) { return exchange.bytes == 1500 * 1024; });
        }));
        // clang-format on
        static_cast<void>(pumpUntil([] { return false; }, std::chrono::milliseconds(300)));
        EXPECT_FALSE(result) << "The install waits for the record that the store writes.";

        gate.open();
        ASSERT_TRUE(pumpUntil([&result] { return result.has_value(); }));
        ASSERT_FALSE(result->isOk());
        EXPECT_TRUE(result->getFailure().isRetryable());
    }

    const std::unique_ptr<Client> restarted = connect();
    EXPECT_LT(requireOffer(*restarted).downloadBytes, whole);
}

TEST_F(UpdaterTest, FallsBackToThePreviousContentWhenTheActiveOneIsDamaged) {
    publish(makeUpdate(2));
    haylen::content::Digest second;
    {
        const std::unique_ptr<Client> client = connect();
        ASSERT_TRUE(install(*client, requireOffer(*client)).isOk());
        publish(makeUpdate(3));
        const haylen::content::UpdateOffer offer = requireOffer(*client);
        second = offer.content->manifest->getId();
        ASSERT_TRUE(install(*client, offer).isOk());
    }
    std::filesystem::resize_file(store.getPath() / "manifests" / (second.toHex() + ".hmanifest"), 100);

    const std::unique_ptr<Client> client = connect();
    EXPECT_EQ(readText(*client->package, "content/data/config.json"), R"({"level": 2})");
    const std::optional<haylen::content::ReleasePackage::Recovery> recovery = client->package->takeRecovery();
    ASSERT_TRUE(recovery);
    EXPECT_EQ(recovery->failed, second);
    EXPECT_FALSE(client->package->takeRecovery()) << "A fallback is reported once.";
    EXPECT_FALSE(client->package->getStore()->getState().active.isZero());
    EXPECT_TRUE(client->package->getStore()->getState().previous.isZero());
}

TEST_F(UpdaterTest, FallsBackToTheContentThatShipsWhenNoDownloadIsUsable) {
    publish(makeUpdate(2));
    {
        const std::unique_ptr<Client> client = connect();
        ASSERT_TRUE(install(*client, requireOffer(*client)).isOk());
    }
    std::filesystem::remove_all(store.getPath() / "manifests");

    const std::unique_ptr<Client> client = connect();
    EXPECT_EQ(readText(*client->package, "content/data/config.json"), R"({"level": 1})");
    ASSERT_TRUE(client->package->takeRecovery());
    EXPECT_TRUE(client->package->getStore()->getState().active.isZero());
}

TEST_F(UpdaterTest, ReplacesARecordThatTheDeviceDamaged) {
    publish(makeUpdate(2));
    {
        const std::unique_ptr<Client> client = connect();
        ASSERT_TRUE(install(*client, requireOffer(*client)).isOk());
    }
    for (const std::filesystem::directory_entry& segment : std::filesystem::directory_iterator(store.getPath() / "segments")) {
        std::filesystem::resize_file(segment.path(), std::filesystem::file_size(segment.path()) - 1);
    }

    // The record that lost its end leaves the store when the store opens, so the content needs it again.
    const std::unique_ptr<Client> client = connect();
    const std::shared_ptr<const haylen::content::ReleasePackage::Content> content = client->package->getContent();
    EXPECT_THROW(static_cast<void>(client->package->read("content/maps/level.tmj")), haylen::content::Error);
    std::optional<Outcome> fetched;
    const std::vector<haylen::content::Catalog::Chunk> missing = haylen::content::Downloader::findMissing(*content->shards, haylen::content::Updater::getChunks(*content->catalog, haylen::content::Delivery::Required, {}));
    EXPECT_FALSE(missing.empty());
    client->downloader->fetch(content->shards, missing, [client = client.get()](const haylen::content::ShardReference& pack) { return client->updater->locate(pack); }, {.onComplete = [&fetched](Outcome result) { fetched.emplace(std::move(result)); }});
    ASSERT_TRUE(pumpUntil([&fetched] { return fetched.has_value(); }));
    ASSERT_TRUE(fetched->isOk()) << fetched->getFailure().what();
    EXPECT_EQ(client->package->read("content/maps/level.tmj"), makeUpdate(2).at("content/maps/level.tmj"));
}

TEST_F(UpdaterTest, ReadsInWhatTheStoreHoldsInsteadOfDownloadingItAgain) {
    publish(makeUpdate(2));
    {
        const auto client = std::make_unique<Client>(*this, std::make_unique<test::BrowserStoreFiles>(store.getPath()));
        ASSERT_TRUE(install(*client, requireOffer(*client)).isOk());
    }

    // A store of the web reads records in only when they are needed, so a new visit starts with none of them readable.
    auto files = std::make_unique<test::BrowserStoreFiles>(store.getPath());
    test::BrowserStoreFiles& browser = *files;
    const auto client = std::make_unique<Client>(*this, std::move(files));
    try {
        static_cast<void>(client->package->read("content/maps/level.tmj"));
        ADD_FAILURE() << "A record that the store did not read in is not readable.";
    } catch (const haylen::content::Error& error) {
        // The failure names the file that the app read, the pack and the record it needed.
        EXPECT_EQ(error.getDetails().path, "content/maps/level.tmj");
        EXPECT_EQ(error.getDetails().packId.size(), haylen::content::Digest::kSize * 2);
        EXPECT_EQ(error.getDetails().storedId.size(), haylen::content::Digest::kSize * 2);
        EXPECT_EQ(error.getDetails().contentId.size(), haylen::content::Digest::kSize * 2);
    }

    const std::shared_ptr<const haylen::content::ReleasePackage::Content> content = client->package->getContent();
    const std::vector<haylen::content::Catalog::Chunk> missing = haylen::content::Downloader::findMissing(*content->shards, haylen::content::Updater::getChunks(*content->catalog, haylen::content::Delivery::Required, {}));
    ASSERT_FALSE(missing.empty());
    EXPECT_EQ(haylen::content::Downloader::measure(missing, *client->package->getStore()), 0U) << "Reading records in downloads nothing.";
    server.clearExchanges();

    std::optional<Outcome> fetched;
    std::uint64_t total = 0;
    // clang-format off
    client->downloader->fetch(content->shards, missing, [&client](const haylen::content::ShardReference& pack) { return client->updater->locate(pack); }, {
        .onProgress = [&total](const haylen::content::Downloader::Progress& progress) { total = std::max(total, progress.totalBytes); },
        .onComplete = [&fetched](Outcome result) { fetched.emplace(std::move(result)); },
    }, haylen::content::Downloader::Priority::Foreground, haylen::content::Downloader::Use::Read);
    // clang-format on
    ASSERT_TRUE(pumpUntil([&fetched] { return fetched.has_value(); }));
    ASSERT_TRUE(fetched->isOk()) << fetched->getFailure().what();
    EXPECT_EQ(total, 0U);
    EXPECT_EQ(server.getExchanges().size(), 0U) << "Nothing downloads that the store holds.";
    EXPECT_EQ(browser.getLoadedCount(), missing.size());
    EXPECT_EQ(client->package->read("content/maps/level.tmj"), makeUpdate(2).at("content/maps/level.tmj"));
}

TEST_F(UpdaterTest, LetsBackgroundWorkHoldOneRequestAndTheForegroundGoFirst) {
    Files update = game;
    for (const char* name : {"content/extra/a.bin", "content/extra/b.bin", "content/extra/c.bin"}) {
        update[name] = test::TestFiles::randomBytes(200 * 1024, static_cast<std::uint64_t>(name[14]));
    }

    publish(update);
    const std::unique_ptr<Client> client = connect();
    const haylen::content::UpdateOffer offer = requireOffer(*client);
    const auto locate = [&client](const haylen::content::ShardReference& pack) { return client->updater->locate(pack); };
    std::vector<std::string> finished;
    // clang-format off
    const auto chunksOf = [&offer](std::string_view path) {
        const haylen::content::Catalog& catalog = *offer.content->catalog;
        const haylen::content::Catalog::File file = test::CatalogFiles::find(catalog, path);
        std::vector<haylen::content::Catalog::Chunk> chunks;
        for (std::uint64_t part = file.firstPart; part < file.firstPart + file.partCount; ++part) {
            chunks.push_back(catalog.getChunk(catalog.getPart(part).chunk));
        }

        return chunks;
    };
    const auto fetch = [&](std::string_view path, haylen::content::Downloader::Priority priority) {
        client->downloader->fetch(offer.content->shards, chunksOf(path), locate, {.onComplete = [&finished, name = std::string(path)](const Outcome& outcome) {
            EXPECT_TRUE(outcome.isOk()) << outcome.getFailure().what();
            finished.push_back(name);
        }}, priority);
    };
    // clang-format on
    server.clearExchanges();
    server.setDelay(150);

    // The first background request reads the header and the index of the shard before its range starts, so the requests after it plan ranges of their own.
    fetch("content/extra/a.bin", haylen::content::Downloader::Priority::Background);
    ASSERT_TRUE(pumpUntil([&client] { return client->downloader->getStatistics().requests >= 3; }));
    fetch("content/extra/b.bin", haylen::content::Downloader::Priority::Background);
    fetch("content/extra/c.bin", haylen::content::Downloader::Priority::Foreground);
    ASSERT_TRUE(pumpUntil([&finished] { return finished.size() == 3; }));

    EXPECT_EQ(finished.back(), "content/extra/b.bin") << "The second background request starts only once the first ends.";
    EXPECT_EQ(server.getMostConcurrent(), 2) << "The second background request waits for the first, while the foreground one runs next to it.";
}

// A cancel right after the start of an install meets it while it still checks the room of the device, before any download exists that could end.
TEST_F(UpdaterTest, CancelsAnInstallBeforeItsDownloadStarts) {
    publish(makeUpdate(2));
    const std::unique_ptr<Client> client = connect();
    const haylen::content::UpdateOffer offer = requireOffer(*client);
    server.clearExchanges();

    std::optional<Outcome> result;
    client->updater->install(offer, {}, [&result](Outcome outcome) { result.emplace(std::move(outcome)); });
    client->updater->cancel();
    ASSERT_TRUE(pumpUntil([&result] { return result.has_value(); }));
    ASSERT_FALSE(result->isOk());
    EXPECT_EQ(result->getFailure().getCode(), haylen::content::Error::Code::NetworkCancelled);
    EXPECT_EQ(server.getSentBytes(), 0U);

    EXPECT_TRUE(install(*client, offer).isOk()) << "The next install starts afresh.";
}

TEST_F(UpdaterTest, SharesOneDownloadAmongRequestsAndKeepsItForTheOnesThatStay) {
    publish(makeUpdate(2));
    const std::unique_ptr<Client> client = connect();
    const haylen::content::UpdateOffer offer = requireOffer(*client);
    server.clearExchanges();

    std::optional<Outcome> first;
    std::optional<Outcome> second;
    const auto locate = [&client](const haylen::content::ShardReference& pack) { return client->updater->locate(pack); };
    const std::uint64_t cancelled = client->downloader->fetch(offer.content->shards, offer.missing, locate, {.onComplete = [&first](Outcome result) { first.emplace(std::move(result)); }});
    client->downloader->fetch(offer.content->shards, offer.missing, locate, {.onComplete = [&second](Outcome result) { second.emplace(std::move(result)); }});
    client->downloader->cancel(cancelled);
    ASSERT_TRUE(pumpUntil([&first, &second] { return first.has_value() && second.has_value(); }));

    ASSERT_FALSE(first->isOk());
    EXPECT_EQ(first->getFailure().getCode(), haylen::content::Error::Code::NetworkCancelled);
    EXPECT_TRUE(second->isOk()) << second->getFailure().what();
    EXPECT_LE(server.getSentBytes(), offer.downloadBytes + 64 * 1024) << "Both requests share every download.";
}

// A record whose bytes fail their checks fails its request and stops being wanted, so a request after the server serves it right downloads it again.
TEST_F(UpdaterTest, DownloadsARecordAgainAfterItFailedItsChecks) {
    const tools::content::ChannelPublisher::Publication publication = publish(makeUpdate(2));

    // Every new pack serves records with a damaged byte in every block, while its header and its index stay whole.
    std::map<std::string, std::string> originals;
    for (const haylen::content::ShardReference& reference : publication.newPacks) {
        const std::string pack = haylen::content::PublicationLayout::getPackPath(reference);
        std::string bytes = test::TestFiles::readText(tree.getPath() / pack);
        originals.emplace(pack, bytes);
        std::array<std::uint8_t, haylen::content::ShardHeader::kSize> header{};
        std::copy_n(bytes.begin(), header.size(), reinterpret_cast<char*>(header.data()));
        const std::uint64_t indexOffset = haylen::content::ShardHeader::parse(header, bytes.size()).indexOffset;
        for (std::uint64_t offset = haylen::content::ShardHeader::kSize + 64; offset < indexOffset; offset += 1024) {
            bytes[offset] = static_cast<char>(~bytes[offset]);
        }

        tree.write(pack, bytes);
        server.touch(pack);
    }

    const std::unique_ptr<Client> client = connect();
    const haylen::content::UpdateOffer offer = requireOffer(*client);
    const auto locate = [&client](const haylen::content::ShardReference& reference) { return client->updater->locate(reference); };
    std::optional<Outcome> first;
    client->downloader->fetch(offer.content->shards, offer.missing, locate, {.onComplete = [&first](Outcome result) { first.emplace(std::move(result)); }});
    ASSERT_TRUE(pumpUntil([&first] { return first.has_value(); }));
    ASSERT_FALSE(first->isOk());

    // Records that the damaged pack sent before may still fail their checks, but every attempt settles, and one that the whole pack serves succeeds.
    for (const auto& [pack, bytes] : originals) {
        tree.write(pack, bytes);
        server.touch(pack);
    }

    Outcome last;
    for (int attempt = 0; attempt < 3; ++attempt) {
        std::optional<Outcome> retried;
        client->downloader->fetch(offer.content->shards, offer.missing, locate, {.onComplete = [&retried](Outcome result) { retried.emplace(std::move(result)); }});
        ASSERT_TRUE(pumpUntil([&retried] { return retried.has_value(); }));
        last = *retried;
        if (last.isOk()) {
            break;
        }
    }

    EXPECT_TRUE(last.isOk()) << last.getFailure().what();
}

TEST_F(UpdaterTest, CollectsWhatNoRetainedContentUses) {
    publish(makeUpdate(2));
    const std::unique_ptr<Client> client = connect();
    for (const int level : {2, 3, 4}) {
        if (level > 2) {
            publish(makeUpdate(level));
        }

        ASSERT_TRUE(install(*client, requireOffer(*client)).isOk());
    }

    const haylen::content::LocalStore::Statistics before = client->package->getStore()->getStatistics();

    EXPECT_GT(collect(*client).removedRecords, 0U);
    EXPECT_LT(client->package->getStore()->getStatistics().records, before.records);
    const std::unique_ptr<Client> restarted = connect();
    EXPECT_EQ(readText(*restarted->package, "content/data/config.json"), R"({"level": 4})");
    EXPECT_EQ(restarted->package->read("content/maps/level.tmj"), makeUpdate(4).at("content/maps/level.tmj"));
}

// A collection decides what it keeps from the state it reads under the lock of the store, so an install that starts while a collection runs never loses its records to it.
TEST_F(UpdaterTest, KeepsTheRecordsOfAnInstallThatStartsWhileACollectionRuns) {
    publish(makeUpdate(2));
    {
        const std::unique_ptr<Client> client = connect();
        ASSERT_TRUE(install(*client, requireOffer(*client)).isOk());
    }

    publish(makeUpdate(3));
    {
        auto files = std::make_unique<test::GatedManifestStoreFiles>(store.getPath());
        test::GatedManifestStoreFiles& gate = *files;
        const auto client = std::make_unique<Client>(*this, std::move(files));
        const haylen::content::UpdateOffer offer = requireOffer(*client);

        // The collection waits for the device while it reads the manifests of the state, and the install starts meanwhile.
        gate.close();
        std::optional<haylen::core::Result<haylen::content::Updater::Collection, haylen::content::Error>> collected;
        client->updater->collect([&collected](haylen::core::Result<haylen::content::Updater::Collection, haylen::content::Error> result) { collected.emplace(std::move(result)); });
        ASSERT_TRUE(pumpUntil([&gate] { return gate.isHolding(); }));
        std::optional<Outcome> installed;
        client->updater->install(offer, {}, [&installed](Outcome result) { installed.emplace(std::move(result)); });
        // The install may end or wait for the device behind the collection, so this wait gives it time without requiring either.
        static_cast<void>(pumpUntil([&installed] { return installed.has_value(); }, std::chrono::seconds(2)));

        gate.open();
        ASSERT_TRUE(pumpUntil([&collected, &installed] { return collected.has_value() && installed.has_value(); }, std::chrono::seconds(20)));
        EXPECT_TRUE(collected->isOk()) << collected->getFailure().what();
        EXPECT_TRUE(installed->isOk()) << installed->getFailure().what();
    }

    const std::unique_ptr<Client> restarted = connect();
    EXPECT_FALSE(restarted->package->takeRecovery());
    EXPECT_EQ(readText(*restarted->package, "content/data/config.json"), R"({"level": 3})");
    EXPECT_EQ(restarted->package->read("content/maps/level.tmj"), makeUpdate(3).at("content/maps/level.tmj"));
}

} // namespace haylen::lua::content
