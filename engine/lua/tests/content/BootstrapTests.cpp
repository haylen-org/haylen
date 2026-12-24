#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "content/BytecodeCompiler.hpp"
#include "content/LocalStore.hpp"
#include "content/ReleasePackage.hpp"
#include "content/format/StoreState.hpp"
#include "core/kernel/ServiceRegistry.hpp"
#include "haylen/content/Bootstrap.hpp"
#include "haylen/content/BundledPackage.hpp"
#include "haylen/content/EmbeddedKeyProvider.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/content/KeyProvidersClient.hpp"
#include "haylen/content/StoreFiles.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/lua/Application.hpp"
#include "haylen/test/FakeContentKeyProvider.hpp"
#include "support/Owners.hpp"
#include "support/PluginKeyProvider.hpp"
#include "support/ReleaseFixture.hpp"
#include "support/ServiceKeyProvider.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::content {

class BootstrapTest : public ::testing::Test {
  protected:
    // The read of the keys that an answer starts and whether the answer saw it end, which both outlive the answer.
    struct KeyRead {
        std::future<std::shared_ptr<const haylen::content::KeyRing>> keys;
        std::promise<bool> readable;
    };

    // The files of a content store that a port keeps in memory, written from the public headers alone, which keep every file that the store reads and writes.
    class MemoryStoreFiles final : public haylen::content::StoreFiles {
      public:
        explicit MemoryStoreFiles(std::map<std::string, std::vector<std::uint8_t>>& storage) : files(storage) {}

        [[nodiscard]] std::optional<std::vector<std::uint8_t>> read(const std::string& name) const override {
            const auto found = files.find(name);
            return found == files.end() ? std::nullopt : std::optional(found->second);
        }

        void write(const std::string& name, std::span<const std::uint8_t> bytes) override {
            files[name].assign(bytes.begin(), bytes.end());
        }

        std::uint64_t append(const std::string& name, std::span<const std::uint8_t> bytes) override {
            std::vector<std::uint8_t>& file = files[name];
            const std::uint64_t offset = file.size();
            file.insert(file.end(), bytes.begin(), bytes.end());
            return offset;
        }

        void sync(const std::string&) override {}

        void truncate(const std::string& name, std::uint64_t size) override {
            files[name].resize(size);
        }

        void remove(const std::string& name) override {
            files.erase(name);
        }

        [[nodiscard]] std::uint64_t getSize(const std::string& name) const override {
            const auto found = files.find(name);
            return found == files.end() ? 0 : found->second.size();
        }

        [[nodiscard]] std::vector<std::string> list(const std::string& folder) const override {
            std::vector<std::string> names;
            const std::string prefix = folder + "/";
            for (const auto& [name, bytes] : files) {
                if (name.starts_with(prefix) && name.find('/', prefix.size()) == std::string::npos) {
                    names.push_back(name.substr(prefix.size()));
                }
            }

            return names;
        }

        void readRange(const std::string& name, std::uint64_t offset, std::span<std::uint8_t> target) const override {
            const auto found = files.find(name);
            if (found == files.end() || offset + target.size() > found->second.size()) {
                throw haylen::content::Error(haylen::content::Error::Code::CacheCorrupt, "The file \"" + name + "\" of the store ends before the range.");
            }

            std::ranges::copy(std::span(found->second).subspan(offset, target.size()), target.begin());
        }

        [[nodiscard]] std::uint64_t getAvailableSpace() const override {
            return std::uint64_t{1} << 30U;
        }

      private:
        std::map<std::string, std::vector<std::uint8_t>>& files;
    };

    static constexpr std::chrono::seconds kAnswerTimeout{10};

    BootstrapTest() {
        release.build({{"haylen.json", R"({"name": "Bootstrap", "identifier": "com.haylen.app.tests"})"}, {"source/main.lua", "loaded = true"}, {"content/data/config.json", R"({"level": 3})"}});
    }

    // The tests run in the process of the development player, which carries no bootstrap, so every app of a later test plays in development.
    void SetUp() override {
        ASSERT_EQ(haylen::content::Bootstrap::find(), nullptr) << "A test of the process left the bootstrap of a release build installed.";
    }

    // Runs checks that install the bootstrap of the process in a process of their own, which ends with whether every check held, so the process of the tests keeps none.
    void checkInOwnProcess(const std::function<void()>& checks) {
        GTEST_FLAG_SET(death_test_style, "threadsafe");
        EXPECT_EXIT(
            {
                checks();
                std::exit(::testing::Test::HasFailure() ? 1 : 0);
            },
            ::testing::ExitedWithCode(0), "");
    }

    void installTheBootstrap() {
        EXPECT_TRUE(haylen::content::Bootstrap::install(makeBootstrap()));
        ASSERT_NE(haylen::content::Bootstrap::find(), nullptr);
        EXPECT_EQ(haylen::content::Bootstrap::find()->identifier, test::ReleaseFixture::kIdentifier);
        EXPECT_EQ(haylen::content::Bootstrap::find()->keys->getKeyIds(), std::vector{getKeyId()});
    }

    // The bootstrap that a release build of the test app compiles in.
    [[nodiscard]] haylen::content::Bootstrap makeBootstrap() const {
        haylen::content::Bootstrap bootstrap{.identifier = std::string(test::ReleaseFixture::kIdentifier), .appBuild = test::ReleaseFixture::kAppBuild, .profile = std::string(test::ReleaseFixture::kProfile), .moduleAbi = release.getCompiler().getAbi()};
        haylen::content::Bootstrap::PublicKey trusted{};
        std::ranges::copy(release.getSigningKey().getVerifyingKey().getBytes(), trusted.begin());
        bootstrap.trustedKeys.push_back(trusted);
        bootstrap.keys = std::make_shared<const haylen::content::EmbeddedKeyProvider>(std::vector{haylen::content::EmbeddedKeyProvider::seal(getKeyId(), test::ReleaseFixture::makeKey(1))});
        return bootstrap;
    }

    // The release of the test app with the keys of its build and a provider that gives the keys that later content needs.
    [[nodiscard]] std::unique_ptr<haylen::content::ReleasePackage> openWithProvider(std::shared_ptr<const haylen::content::KeyProvider> provider) const {
        const haylen::content::VerifyingKey trusted = release.getSigningKey().getVerifyingKey();
        return std::make_unique<haylen::content::ReleasePackage>(release.getFiles(), release.getKeys(), std::span(&trusted, 1), release.getCompatibility(), nullptr, std::move(provider));
    }

    // Asks the release for a key and returns whether it gave the key and another thread could read the keys of the release while the answer ran. The read outlives the answer, so a release that answers under its lock fails the check instead of waiting for itself.
    [[nodiscard]] static bool acquireAndReadKeys(haylen::content::ReleasePackage& package, const haylen::content::Digest& id) {
        const auto read = std::make_shared<KeyRead>();
        std::future<bool> readable = read->readable.get_future();
        // clang-format off
        package.acquireKey(id, [&package, read](bool given) {
            read->keys = std::async(std::launch::async, &haylen::content::ReleasePackage::getKeys, &package);
            read->readable.set_value(given && read->keys.wait_for(std::chrono::seconds(5)) == std::future_status::ready);
        });
        // clang-format on
        return awaitAnswer(std::move(readable));
    }

    // Waits for the answer to a request for a key, which another thread may give, and fails the test when it never arrives.
    [[nodiscard]] static bool awaitAnswer(std::future<bool> answer) {
        if (answer.wait_for(kAnswerTimeout) != std::future_status::ready) {
            throw std::runtime_error("The request for a key was never answered.");
        }

        return answer.get();
    }

    [[nodiscard]] haylen::content::KeyProvider::KeyId getKeyId() const {
        haylen::content::KeyProvider::KeyId id{};
        std::ranges::copy(release.getContentKey()->getId().getBytes(), id.begin());
        return id;
    }

    static void expectCode(haylen::content::Error::Code code, const std::function<void()>& action) {
        try {
            action();
            ADD_FAILURE() << "The action must fail.";
        } catch (const haylen::content::Error& error) {
            EXPECT_EQ(error.getCode(), code) << error.what();
            EXPECT_EQ(std::string(error.what()).find(haylen::content::Digest(test::ReleaseFixture::makeKey(1)).toHex()), std::string::npos) << "No message names a key.";
        }
    }

    test::ReleaseFixture release{std::make_shared<lua::content::BytecodeCompiler>()};
};

TEST_F(BootstrapTest, SealsKeysThatOnlyTheProviderOpens) {
    const haylen::content::KeyProvider::Key key = test::ReleaseFixture::makeKey(1);
    const haylen::content::EmbeddedKeyProvider::SealedKey sealed = haylen::content::EmbeddedKeyProvider::seal(getKeyId(), key);
    EXPECT_NE(sealed.sealed, key);
    EXPECT_NE(sealed.mask, key);
    EXPECT_EQ(haylen::content::EmbeddedKeyProvider::seal(getKeyId(), key).sealed, sealed.sealed) << "The same key always seals to the same constants.";

    const haylen::content::EmbeddedKeyProvider provider({sealed});
    EXPECT_EQ(provider.getKeyIds(), std::vector{getKeyId()});
    haylen::content::KeyProvider::Key opened{};
    ASSERT_TRUE(provider.getKey(getKeyId(), opened));
    EXPECT_EQ(opened, key);
    EXPECT_FALSE(provider.getKey(haylen::content::KeyProvider::KeyId{}, opened));
}

TEST_F(BootstrapTest, OpensTheReleaseOfItsApp) {
    const std::unique_ptr<haylen::io::Package> package = haylen::content::ReleasePackage::open(release.getFiles(), makeBootstrap());
    EXPECT_EQ(package->readAssetText("data/config.json"), R"({"level": 3})");
    EXPECT_TRUE(package->isModuleBytecode("source/main.lua"));

    // A development build ships the package itself, which opens as it is with or without a bootstrap.
    const auto plain = std::make_shared<haylen::io::MemoryPackage>("plain", std::map<std::string, std::vector<std::uint8_t>>{{"haylen.json", test::TestFiles::bytes("{}")}});
    EXPECT_EQ(haylen::content::BundledPackage::open(plain, nullptr), plain);
    const haylen::content::Bootstrap bootstrap = makeBootstrap();
    const std::shared_ptr<haylen::io::Package> folder = haylen::io::Package::openDirectory(release.getFolder());
    EXPECT_TRUE(haylen::content::BundledPackage::open(folder, &bootstrap)->isModuleBytecode("source/main.lua"));
}

// A port opens the release that ships with its app through the public API, with the files of a content store of its own, which every file of the store goes through.
TEST_F(BootstrapTest, OpensItsStoreInTheFilesThatAPortGives) {
    std::map<std::string, std::vector<std::uint8_t>> storage;
    std::string openedFor;
    const haylen::content::Bootstrap bootstrap = makeBootstrap();
    // clang-format off
    const std::shared_ptr<haylen::io::Package> package = haylen::content::BundledPackage::open(haylen::io::Package::openDirectory(release.getFolder()), &bootstrap, [&](std::string_view identifier) {
        openedFor = identifier;
        return std::make_unique<MemoryStoreFiles>(storage);
    });
    // clang-format on
    EXPECT_EQ(openedFor, test::ReleaseFixture::kIdentifier);
    EXPECT_EQ(package->readAssetText("data/config.json"), R"({"level": 3})");

    const auto* opened = dynamic_cast<const haylen::content::ReleasePackage*>(package.get());
    ASSERT_NE(opened, nullptr);
    ASSERT_NE(opened->getStore(), nullptr);
    const haylen::content::Digest shard(test::ReleaseFixture::makeKey(9));
    const std::vector<std::uint8_t> index = test::TestFiles::bytes("index");
    opened->getStore()->writeShardIndex(shard, index);
    opened->getStore()->commit([](haylen::content::StoreState&) {});
    EXPECT_EQ(opened->getStore()->readShardIndex(shard), index);
    EXPECT_FALSE(storage.empty()) << "The store keeps its files in the files that the port gave.";
}

// A release build never plays plain files that someone put in the place of its release.
TEST_F(BootstrapTest, RefusesPlainFilesInThePlaceOfItsRelease) {
    const auto plain = std::make_shared<haylen::io::MemoryPackage>("plain", std::map<std::string, std::vector<std::uint8_t>>{{"haylen.json", test::TestFiles::bytes("{}")}, {"source/main.lua", test::TestFiles::bytes("print('swapped')")}});
    const haylen::content::Bootstrap bootstrap = makeBootstrap();
    expectCode(haylen::content::Error::Code::MissingManifest, [&] { static_cast<void>(haylen::content::BundledPackage::open(plain, &bootstrap)); });
}

TEST_F(BootstrapTest, RefusesReleasesItHasNoKeysFor) {
    expectCode(haylen::content::Error::Code::KeyUnavailable, [&] { static_cast<void>(haylen::content::BundledPackage::open(haylen::io::Package::openDirectory(release.getFolder()), nullptr)); });

    haylen::content::Bootstrap damaged = makeBootstrap();
    haylen::content::EmbeddedKeyProvider::SealedKey sealed = haylen::content::EmbeddedKeyProvider::seal(getKeyId(), test::ReleaseFixture::makeKey(1));
    sealed.sealed[0] ^= 1;
    damaged.keys = std::make_shared<const haylen::content::EmbeddedKeyProvider>(std::vector{sealed});
    expectCode(haylen::content::Error::Code::KeyUnavailable, [&] { static_cast<void>(haylen::content::ReleasePackage::open(release.getFiles(), damaged)); });

    haylen::content::Bootstrap other = makeBootstrap();
    const haylen::content::KeyProvider::Key otherKey = test::ReleaseFixture::makeKey(2);
    haylen::content::KeyProvider::KeyId otherId{};
    std::ranges::copy(haylen::content::ContentKey(otherKey).getId().getBytes(), otherId.begin());
    other.keys = std::make_shared<const haylen::content::EmbeddedKeyProvider>(std::vector{haylen::content::EmbeddedKeyProvider::seal(otherId, otherKey)});
    expectCode(haylen::content::Error::Code::UnknownKeyId, [&] { static_cast<void>(haylen::content::ReleasePackage::open(release.getFiles(), other)); });

    haylen::content::Bootstrap otherApp = makeBootstrap();
    otherApp.identifier = "com.haylen.app.other";
    expectCode(haylen::content::Error::Code::ManifestIncompatible, [&] { static_cast<void>(haylen::content::ReleasePackage::open(release.getFiles(), otherApp)); });
}

TEST_F(BootstrapTest, InstallsTheBootstrapOfTheRunningApp) {
    checkInOwnProcess([this] { installTheBootstrap(); });
}

// A plugin of the process gives keys through `haylen.content.KeyProviders`, which every release asks after the keys of its bootstrap, so the keys of the plugin open the release.
TEST_F(BootstrapTest, OpensAReleaseWithTheKeysOfAPluginOfTheProcess) {
    // The plugin keeps its provider until the kernel lets it go, so it outlives the kernel.
    test::PluginKeyProvider held(std::make_shared<const haylen::content::EmbeddedKeyProvider>(std::vector{haylen::content::EmbeddedKeyProvider::seal(getKeyId(), test::ReleaseFixture::makeKey(1))}));
    haylen::core::Kernel kernel;
    const std::optional<HaylenObject> found = kernel.getServices().find(haylen::content::KeyProvidersClient::kName);
    ASSERT_TRUE(found.has_value());
    const haylen::content::KeyProvidersClient providers(*found);
    const HaylenHandle heldProvider = providers.add(held.getClient(), haylen::test::Owners::make(kernel));

    // The build compiles in no key of the release, so the key of the plugin opens it.
    haylen::content::Bootstrap bootstrap = makeBootstrap();
    bootstrap.keys = std::make_shared<const haylen::content::EmbeddedKeyProvider>(std::vector<haylen::content::EmbeddedKeyProvider::SealedKey>{});
    {
        const std::unique_ptr<haylen::content::ReleasePackage> package = haylen::content::ReleasePackage::open(release.getFiles(), bootstrap);
        EXPECT_EQ(package->readAssetText("data/config.json"), R"({"level": 3})");
        EXPECT_EQ(held.getReleases(), 0);
    }

    // A removed provider leaves the releases that open from then on, and the engine lets it go.
    providers.remove(heldProvider);
    EXPECT_EQ(held.getReleases(), 1);
    EXPECT_THROW(providers.remove(heldProvider), haylen::core::ContractError);
}

// A provider whose service is out of reach may fail a request or let go of its callback, and what waits for the key hears that it did not come instead of waiting for good.
TEST_F(BootstrapTest, AnswersTheRequestThatAPluginFailsOrLetsGoOf) {
    test::FakeContentKeyProvider silent;
    haylen::core::Kernel kernel;
    const std::optional<HaylenObject> found = kernel.getServices().find(haylen::content::KeyProvidersClient::kName);
    ASSERT_TRUE(found.has_value());
    const haylen::content::KeyProvidersClient providers(*found);
    const HaylenHandle added = providers.add(silent.getClient(), haylen::test::Owners::make(kernel));
    {
        const std::unique_ptr<haylen::content::ReleasePackage> package = haylen::content::ReleasePackage::open(release.getFiles(), makeBootstrap());
        const haylen::content::Digest later(test::ServiceKeyProvider::identify(test::ReleaseFixture::makeKey(2)));
        std::vector<bool> answers;
        // clang-format off
        silent.answers.requestKey = [](std::span<const std::byte>, HaylenCallback done) {
            const haylen::core::ContractCallback refused(done);
            throw haylen::core::ContractError(HAYLEN_RESULT_FAILED, "The service of the game is out of reach.");
        };
        // clang-format on
        package->acquireKey(later, [&answers](bool given) { answers.push_back(given); });
        EXPECT_EQ(answers, std::vector<bool>{false});

        silent.answers.requestKey = [](std::span<const std::byte>, HaylenCallback done) { haylen::core::ContractCallback(done).release(); };
        package->acquireKey(later, [&answers](bool given) { answers.push_back(given); });
        EXPECT_EQ(answers, (std::vector<bool>{false, false}));
    }

    providers.remove(added);
}

// An answer may read the keys of the release, which a lock that the release held while it answered would keep from it for good.
TEST_F(BootstrapTest, AnswersAKeyRequestWithoutHoldingItsLock) {
    const auto service = std::make_shared<test::ServiceKeyProvider>();
    const haylen::content::KeyProvider::Key later = test::ReleaseFixture::makeKey(2);
    service->allow(later);
    const std::unique_ptr<haylen::content::ReleasePackage> package = openWithProvider(service);
    const haylen::content::Digest laterId(test::ServiceKeyProvider::identify(later));

    EXPECT_TRUE(acquireAndReadKeys(*package, release.getContentKeyId()));
    EXPECT_TRUE(acquireAndReadKeys(*package, laterId));
    EXPECT_TRUE(package->getKeys()->contains(laterId));
}

// Two requests that race for a key the release lacks ask the provider once, and both hear its answer.
TEST_F(BootstrapTest, AsksTheProviderOnceForAKeyThatRequestsRaceFor) {
    const auto service = std::make_shared<test::ServiceKeyProvider>();
    const haylen::content::KeyProvider::Key later = test::ReleaseFixture::makeKey(2);
    service->allow(later);
    service->holdAnswers();
    const std::unique_ptr<haylen::content::ReleasePackage> package = openWithProvider(service);
    const haylen::content::Digest laterId(test::ServiceKeyProvider::identify(later));

    const auto first = std::make_shared<std::promise<bool>>();
    const auto second = std::make_shared<std::promise<bool>>();
    std::future<bool> firstAnswer = first->get_future();
    std::future<bool> secondAnswer = second->get_future();
    const std::function<void(bool)> answerFirst = [first](bool given) { first->set_value(given); };
    const std::function<void(bool)> answerSecond = [second](bool given) { second->set_value(given); };
    {
        const std::jthread firstRequest(&haylen::content::ReleasePackage::acquireKey, package.get(), laterId, answerFirst);
        const std::jthread secondRequest(&haylen::content::ReleasePackage::acquireKey, package.get(), laterId, answerSecond);
    }
    EXPECT_EQ(service->getRequests(), 1);

    service->releaseAnswers();
    EXPECT_TRUE(awaitAnswer(std::move(firstAnswer)));
    EXPECT_TRUE(awaitAnswer(std::move(secondAnswer)));
    EXPECT_TRUE(package->getKeys()->contains(laterId));
}

} // namespace haylen::lua::content
