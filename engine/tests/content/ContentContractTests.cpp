#include <gtest/gtest.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "content/ContractPackSource.hpp"
#include "content/ContractTransport.hpp"
#include "content/ProcessStores.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/content/PackSource.hpp"
#include "haylen/content/PackSourceClient.hpp"
#include "haylen/content/PackSourceProvider.hpp"
#include "haylen/content/PackSourcesClient.hpp"
#include "haylen/content/StoreFiles.hpp"
#include "haylen/content/StoreFilesClient.hpp"
#include "haylen/content/StoreFilesProvider.hpp"
#include "haylen/content/StoreProvider.hpp"
#include "haylen/content/StoresClient.hpp"
#include "haylen/content/TransferClient.hpp"
#include "haylen/content/TransferProvider.hpp"
#include "haylen/content/Transport.hpp"
#include "haylen/content/TransportClient.hpp"
#include "haylen/content/TransportProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Result.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::content {

// Plugins of every language serve the delivery of the content through the contract: the transport that downloads it, the sources of packs that a store installs and the files of the local content store, which reach the content manager as its own C++ faces.
class ContentContractTest : public ::testing::Test {
  protected:
    // A transport that hands the test the callback of its one download and records the cancellations, or refuses every download.
    class HeldTransport final : public TransportProvider {
      public:
        class HeldTransfer final : public TransferProvider {
          public:
            explicit HeldTransfer(HeldTransport& owner) noexcept : transport(owner) {}

            void cancel() noexcept override {
                ++transport.cancels;
            }
            [[nodiscard]] bool isActive() noexcept override {
                return true;
            }
            void release() noexcept override {
                ++transport.releases;
            }

          private:
            HeldTransport& transport;
        };

        [[nodiscard]] TransferClient fetch(const TransportClient::Request& request, HaylenCallback events) override {
            if (refuses) {
                core::ContractCallback(events).release();
                throw core::ContractError(HAYLEN_RESULT_FAILED, "The transport of the test refuses every download.");
            }

            url = std::string(request.url);
            size = request.size;
            timeout = std::chrono::round<std::chrono::milliseconds>(std::chrono::duration<double>(request.timeout));
            listener = core::ContractCallback(events);
            return transfer.getClient();
        }

        void report(const TransportClient::Event& event) const {
            const HaylenContentTransportEvent arguments = TransportClient::Event::toC(event);
            listener.invoke(arguments.header);
        }

        bool refuses = false;
        std::string url;
        std::uint64_t size = 0;
        std::chrono::milliseconds timeout{};
        int cancels = 0;
        int releases = 0;

      private:
        core::ContractCallback listener;
        HeldTransfer transfer{*this};
    };

    // A source of packs that answers every request with the events that the test names.
    class AnsweringSource final : public PackSourceProvider {
      public:
        void acquire(std::string_view, HaylenCallback events) override {
            const core::ContractCallback listener(events);
            for (const PackSourceClient::Event& event : answers) {
                const HaylenContentPackSourceEvent arguments = PackSourceClient::Event::toC(event);
                listener.invoke(arguments.header);
            }
        }

        void release() noexcept override {
            ++releases;
        }

        std::vector<PackSourceClient::Event> answers;
        int releases = 0;
    };

    // The files of a content store in memory, which refuse every call with the result that the test names.
    class MemoryFiles final : public StoreFilesProvider {
      public:
        [[nodiscard]] bool exists(std::string_view name) override {
            check();
            return files.contains(std::string(name));
        }
        [[nodiscard]] std::uint64_t getSize(std::string_view name) override {
            check();
            const auto found = files.find(std::string(name));
            return found == files.end() ? 0 : found->second.size();
        }
        void readRange(std::string_view name, std::uint64_t offset, varn_dataview* target) override {
            check();
            const std::vector<std::uint8_t>& bytes = files.at(std::string(name));
            const varn::dataview::DataView view = varn::dataview::DataView::share(target);
            std::memcpy(view.data(), bytes.data() + offset, view.size());
        }
        void write(std::string_view name, std::span<const std::byte> data) override {
            check();
            const auto* first = reinterpret_cast<const std::uint8_t*>(data.data());
            files[std::string(name)].assign(first, first + data.size());
        }
        [[nodiscard]] std::uint64_t append(std::string_view name, std::span<const std::byte> data) override {
            check();
            std::vector<std::uint8_t>& bytes = files[std::string(name)];
            const std::uint64_t offset = bytes.size();
            const auto* first = reinterpret_cast<const std::uint8_t*>(data.data());
            bytes.insert(bytes.end(), first, first + data.size());
            return offset;
        }
        void sync(std::string_view) override {
            check();
        }
        void truncate(std::string_view name, std::uint64_t size) override {
            check();
            files[std::string(name)].resize(size);
        }
        void remove(std::string_view name) override {
            check();
            files.erase(std::string(name));
        }
        void list(std::string_view, HaylenSink names) override {
            check();
            for (const auto& [name, bytes] : files) {
                const HaylenContentStoreFilesName listed = StoreFilesClient::Name::toC({.name = name, .next = nullptr});
                names.write(names.user, &listed);
            }
        }
        [[nodiscard]] std::uint64_t getAvailableSpace() override {
            check();
            return 1024;
        }
        void release() noexcept override {
            ++releases;
        }

        HaylenResult refusal = HAYLEN_RESULT_OK;
        std::map<std::string, std::vector<std::uint8_t>> files;
        int releases = 0;

      private:
        void check() const {
            if (refusal != HAYLEN_RESULT_OK) {
                throw core::ContractError(refusal, "The files of the test refuse the call.");
            }
        }
    };

    // A store that opens the one set of files in memory for every app.
    class MemoryStore final : public StoreProvider {
      public:
        [[nodiscard]] StoreFilesClient open(std::string_view identifier) override {
            opened = std::string(identifier);
            return files.getClient();
        }
        void release() noexcept override {
            ++releases;
        }

        MemoryFiles files;
        std::string opened;
        int releases = 0;
    };

    // What a download reported to the content manager.
    struct Report {
        std::optional<Transport::Start> start;
        std::vector<std::uint8_t> bytes;
        std::optional<core::Result<void, Error>> completion;

        // The callbacks of the download hold a share of it for as long as the transport keeps them.
        std::shared_ptr<int> shared = std::make_shared<int>(0);
    };

    [[nodiscard]] std::shared_ptr<Transport::Transfer> fetch(Transport& transport, Report& report, bool refusesBytes = false) {
        // clang-format off
        return transport.fetch({.url = "https://cdn.example.com/a.hpak", .size = 4}, {
            .onStart = [&report](const Transport::Start& start) { report.start = start; },
            .onBytes = [&report, refusesBytes](std::span<const std::uint8_t> bytes) {
                if (refusesBytes) {
                    throw Error(Error::Code::DiskFull, "The device of the test is full.");
                }

                report.bytes.insert(report.bytes.end(), bytes.begin(), bytes.end());
            },
            .onComplete = [&report, shared = report.shared](core::Result<void, Error> result) { report.completion = std::move(result); },
        }, lifetime.getLifetime());
        // clang-format on
    }

    test::EngineFixture fixture;
    core::LifetimeSource lifetime;
};

// The transport holds the download until it completes, so a caller that keeps no transfer hears every event, and the provider hears the release once.
TEST_F(ContentContractTest, ATransportOfAPluginStreamsADownloadToTheContentManager) {
    fixture.frames(1);
    HeldTransport provider;
    ContractTransport transport(provider.getClient(), fixture.engine().getJobs());
    Report report;
    static_cast<void>(fetch(transport, report));
    EXPECT_EQ(provider.releases, 0);
    EXPECT_EQ(provider.url, "https://cdn.example.com/a.hpak");
    EXPECT_EQ(provider.size, 4U);

    const std::vector<std::byte> data{std::byte{1}, std::byte{2}, std::byte{3}, std::byte{4}};
    provider.report({.kind = TransportClient::EventKind::Started, .whole = false, .validator = "v1", .fileSize = 4});
    provider.report({.kind = TransportClient::EventKind::Received, .data = data});
    provider.report({.kind = TransportClient::EventKind::Completed});
    ASSERT_TRUE(report.start.has_value());
    EXPECT_EQ(report.start->validator, "v1");
    EXPECT_EQ(report.start->fileSize, std::optional<std::uint64_t>(4));
    EXPECT_EQ(report.bytes, (std::vector<std::uint8_t>{1, 2, 3, 4}));
    ASSERT_TRUE(report.completion.has_value());
    EXPECT_TRUE(report.completion->isOk());

    EXPECT_TRUE(fixture.frameUntil([&provider] { return provider.releases == 1; }));
}

// A content delivery network answers a range of a shard that it has not cached yet with the whole shard, which the time of the few bytes of the range would cut.
TEST_F(ContentContractTest, ARangeOfAShardLeavesTheTimeForTheWholeShard) {
    constexpr std::uint64_t kShardSize = std::uint64_t{1} << 30;
    HeldTransport provider;
    ContractTransport transport(provider.getClient(), fixture.engine().getJobs());
    static_cast<void>(transport.fetch({.url = "https://cdn.example.com/a.hpak", .size = 4, .fileSize = kShardSize}, {.onComplete = [](const core::Result<void, Error>&) {}}, lifetime.getLifetime()));
    EXPECT_GE(provider.timeout, Transport::getTimeout(kShardSize));
}

TEST_F(ContentContractTest, ADownloadEndsWithItsOwnerAndTheRestWithTheTransport) {
    fixture.frames(1);
    HeldTransport provider;
    Report report;
    {
        ContractTransport transport(provider.getClient(), fixture.engine().getJobs());
        const std::shared_ptr<Transport::Transfer> transfer = fetch(transport, report);
        lifetime.end();
        EXPECT_EQ(provider.cancels, 1);
        EXPECT_FALSE(transfer->isActive());
        EXPECT_TRUE(fixture.frameUntil([&provider] { return provider.releases == 1; }));
        EXPECT_EQ(report.shared.use_count(), 1) << "The callbacks of a download that ended leave although the caller keeps the transfer.";

        lifetime.restart();
        static_cast<void>(fetch(transport, report));
    }

    EXPECT_EQ(provider.releases, 2);
    EXPECT_EQ(report.shared.use_count(), 1);
    EXPECT_FALSE(report.completion.has_value()) << "A download that its owner or its transport ended reports nothing.";
}

TEST_F(ContentContractTest, ADownloadThatTheCallerCannotTakeCancelsAndKeepsItsReason) {
    fixture.frames(1);
    HeldTransport provider;
    ContractTransport transport(provider.getClient(), fixture.engine().getJobs());
    Report report;
    const std::shared_ptr<Transport::Transfer> transfer = fetch(transport, report, true);

    const std::vector<std::byte> data{std::byte{1}};
    provider.report({.kind = TransportClient::EventKind::Started});
    provider.report({.kind = TransportClient::EventKind::Received, .data = data});
    EXPECT_EQ(provider.cancels, 1);

    provider.report({.kind = TransportClient::EventKind::Failed, .reason = TransportClient::FailureReason::Cancelled, .message = "The download was cancelled."});
    ASSERT_TRUE(report.completion.has_value());
    ASSERT_FALSE(report.completion->isOk());
    EXPECT_EQ(report.completion->getFailure().getCode(), Error::Code::DiskFull);
}

TEST_F(ContentContractTest, AFailedDownloadKeepsTheReasonAndTheStatusOfTheTransport) {
    fixture.frames(1);
    HeldTransport provider;
    ContractTransport transport(provider.getClient(), fixture.engine().getJobs());
    Report report;
    const std::shared_ptr<Transport::Transfer> transfer = fetch(transport, report);

    provider.report({.kind = TransportClient::EventKind::Failed, .reason = TransportClient::FailureReason::Status, .status = 404, .message = "The server answered with the status 404."});
    ASSERT_TRUE(report.completion.has_value() && !report.completion->isOk());
    EXPECT_EQ(report.completion->getFailure().getCode(), Error::Code::UnexpectedHttpStatus);
    EXPECT_EQ(report.completion->getFailure().getDetails().httpStatus, std::optional<int>(404));
}

TEST_F(ContentContractTest, ARefusedDownloadFailsOnTheNextTurnOfTheEventLoop) {
    fixture.frames(1);
    HeldTransport provider;
    provider.refuses = true;
    ContractTransport transport(provider.getClient(), fixture.engine().getJobs());
    Report report;
    const std::shared_ptr<Transport::Transfer> transfer = fetch(transport, report);
    EXPECT_FALSE(report.completion.has_value()) << "A refusal reaches the caller after the fetch returned.";
    EXPECT_FALSE(transfer->isActive());

    ASSERT_TRUE(fixture.frameUntil([&report] { return report.completion.has_value(); }));
    ASSERT_FALSE(report.completion->isOk());
    EXPECT_EQ(report.completion->getFailure().getCode(), Error::Code::NetworkFailed);
}

TEST_F(ContentContractTest, ASourceOfAPluginDeliversAPackOrSaysWhyNot) {
    AnsweringSource provider;
    std::vector<std::uint64_t> received;
    std::optional<core::Result<std::optional<std::filesystem::path>, Error>> folder;
    const PackSource::Delivery deliver = [&folder](core::Result<std::optional<std::filesystem::path>, Error> delivered) { folder = std::move(delivered); };
    {
        ContractPackSource source(provider.getClient(), fixture.engine().getJobs(), {});
        provider.answers = {{.kind = PackSourceClient::EventKind::Progress, .receivedBytes = 5, .totalBytes = 10}, {.kind = PackSourceClient::EventKind::Delivered, .folder = "/packs/forest"}, {.kind = PackSourceClient::EventKind::Absent}};
        source.acquire("forest", [&received](const PackSource::Progress& progress) { received.push_back(progress.receivedBytes); }, deliver);
        EXPECT_EQ(received, std::vector<std::uint64_t>{5});
        ASSERT_TRUE(folder && folder->isOk());
        EXPECT_EQ(folder->getValue(), std::optional(std::filesystem::path("/packs/forest")));

        provider.answers = {{.kind = PackSourceClient::EventKind::Failed, .code = "offline", .message = "The store is offline."}};
        source.acquire("desert", [](const PackSource::Progress&) {}, deliver);
        ASSERT_FALSE(folder->isOk());
        EXPECT_EQ(folder->getFailure().getCode(), Error::Code::StoreAssetUnavailable);
        EXPECT_NE(std::string_view(folder->getFailure().what()).find("desert"), std::string_view::npos);
        EXPECT_EQ(folder->getFailure().getFailure().data.at("sourceCode"), "offline");

        // A source that lets its callback go without an answer fails the delivery in a later frame, so no load waits for it.
        folder.reset();
        provider.answers = {{.kind = PackSourceClient::EventKind::Progress, .receivedBytes = 5, .totalBytes = 10}};
        source.acquire("canyon", [](const PackSource::Progress&) {}, deliver);
        ASSERT_TRUE(fixture.frameUntil([&folder] { return folder.has_value(); }));
        ASSERT_FALSE(folder->isOk());
        EXPECT_STREQ(folder->getFailure().what(), "The source of packs failed to deliver the pack \"canyon\". The source gave no answer.");
    }

    EXPECT_EQ(provider.releases, 1);
}

TEST_F(ContentContractTest, TheSourcesOfPacksOfPluginsLeaveWithTheirOwners) {
    fixture.frames(1);
    const auto sources = fixture.engine().getClient<PackSourcesClient>();
    const auto lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    AnsweringSource provider;
    const HaylenOwner owner = lifetimes.create({});
    const HaylenHandle added = sources.add(provider.getClient(), owner);

    lifetimes.end(owner);
    EXPECT_THROW(sources.remove(added), core::ContractError);
    EXPECT_THROW(sources.add(provider.getClient(), owner), core::ContractError);
}

TEST_F(ContentContractTest, AStoreOfAPluginOpensTheContentStoreUntilItsOwnerEnds) {
    fixture.frames(1);
    const auto stores = fixture.engine().getClient<StoresClient>();
    const auto lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    MemoryStore store;
    const HaylenOwner owner = lifetimes.create({});
    stores.add(store.getClient(), owner);

    std::unique_ptr<StoreFiles> files = ProcessStores::getShared().open("com.haylen.app.tests");
    ASSERT_NE(files, nullptr);
    EXPECT_EQ(store.opened, "com.haylen.app.tests");

    const std::vector<std::uint8_t> first{1, 2};
    const std::vector<std::uint8_t> second{3, 4, 5};
    files->write("state/current", first);
    EXPECT_EQ(files->append("state/current", second), 2U);
    EXPECT_EQ(files->read("state/current"), std::optional(std::vector<std::uint8_t>{1, 2, 3, 4, 5}));
    EXPECT_EQ(files->read("state/missing"), std::nullopt);
    EXPECT_EQ(files->list("state"), std::vector<std::string>{"state/current"});

    std::vector<std::uint8_t> range(2);
    files->readRange("state/current", 3, range);
    EXPECT_EQ(range, (std::vector<std::uint8_t>{4, 5}));

    files.reset();
    EXPECT_EQ(store.files.releases, 1);
    lifetimes.end(owner);
    EXPECT_EQ(store.releases, 1);
    EXPECT_EQ(ProcessStores::getShared().open("com.haylen.app.tests"), nullptr);
}

TEST_F(ContentContractTest, TheRefusalsOfTheFilesOfAPluginBecomeFailuresOfTheContent) {
    fixture.frames(1);
    const auto stores = fixture.engine().getClient<StoresClient>();
    MemoryStore store;
    const HaylenHandle added = stores.add(store.getClient(), test::Owners::make(fixture.engine()));
    const std::unique_ptr<StoreFiles> files = ProcessStores::getShared().open("com.haylen.app.tests");
    ASSERT_NE(files, nullptr);
    const std::vector<std::uint8_t> bytes{1};

    for (const auto& [refusal, code] : {std::pair{HAYLEN_RESULT_DENIED, Error::Code::PermissionDenied}, std::pair{HAYLEN_RESULT_OUT_OF_MEMORY, Error::Code::DiskFull}, std::pair{HAYLEN_RESULT_FAILED, Error::Code::CacheCorrupt}}) {
        store.files.refusal = refusal;
        try {
            files->write("state/current", bytes);
            ADD_FAILURE() << "The files wrote while they refuse with " << refusal << ".";
        } catch (const Error& failure) {
            EXPECT_EQ(failure.getCode(), code) << refusal;
            EXPECT_NE(std::string_view(failure.what()).find("state/current"), std::string_view::npos);
        }
    }

    stores.remove(added);
}

} // namespace haylen::content
