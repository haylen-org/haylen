#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "content/HttpTransport.hpp"
#include "content/RangePlanner.hpp"
#include "haylen/content/Transport.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "support/ContentServer.hpp"
#include "support/LoopbackServer.hpp"
#include "support/SchedulerPump.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestFiles.hpp"

namespace haylen::content {

class HttpTransportTest : public ::testing::Test {
  protected:
    static constexpr std::size_t kFileSize = 300 * 1024;

    struct Outcome {
        std::optional<Transport::Start> start;
        std::vector<std::uint8_t> bytes;
        std::optional<core::Result<void, Error>> result;
    };

    HttpTransportTest() {
        file = test::TestFiles::randomBytes(kFileSize, 5);
        folder.write("packs/ab/pack.hpak", std::string(file.begin(), file.end()));
    }

    std::shared_ptr<Transport::Transfer> fetch(Transport::Request request, Outcome& outcome, core::Lifetime owner = {}) {
        // clang-format off
        return transport.fetch(std::move(request), {
            .onStart = [&outcome](const Transport::Start& start) { outcome.start = start; },
            .onBytes = [&outcome](std::span<const std::uint8_t> bytes) { outcome.bytes.insert(outcome.bytes.end(), bytes.begin(), bytes.end()); },
            .onComplete = [&outcome](core::Result<void, Error> result) { outcome.result = std::move(result); },
        }, std::move(owner));
        // clang-format on
    }

    Outcome run(Transport::Request request) {
        Outcome outcome;
        fetch(std::move(request), outcome);
        if (!test::SchedulerPump::pumpUntil(scheduler, [&outcome] { return outcome.result.has_value(); })) {
            throw std::runtime_error("The transfer never ended.");
        }

        return outcome;
    }

    [[nodiscard]] std::string url(const std::string& path = "packs/ab/pack.hpak") const {
        return server.getUrl() + path;
    }

    [[nodiscard]] std::vector<std::uint8_t> slice(std::uint64_t offset, std::uint64_t size) const {
        return {file.begin() + static_cast<std::ptrdiff_t>(offset), file.begin() + static_cast<std::ptrdiff_t>(offset + size)};
    }

    test::TemporaryDirectory folder;
    std::vector<std::uint8_t> file;
    test::ContentServer server{folder.getPath()};
    varn::runtime::Scheduler scheduler;
    HttpTransport transport{scheduler};
};

TEST_F(HttpTransportTest, FetchesAWholeFile) {
    const Outcome outcome = run({.url = url()});

    ASSERT_TRUE(outcome.result->isOk()) << outcome.result->getFailure().what();
    EXPECT_EQ(outcome.bytes, file);
    ASSERT_TRUE(outcome.start);
    EXPECT_EQ(outcome.start->fileSize, kFileSize);
    EXPECT_FALSE(outcome.start->validator.empty());
}

TEST_F(HttpTransportTest, FetchesExactlyTheRangeItAsksFor) {
    const Outcome outcome = run({.url = url(), .offset = 1000, .size = 70000});

    ASSERT_TRUE(outcome.result->isOk()) << outcome.result->getFailure().what();
    EXPECT_EQ(outcome.bytes, slice(1000, 70000));
    ASSERT_TRUE(outcome.start);
    EXPECT_EQ(outcome.start->fileSize, kFileSize);
    const std::vector<test::ContentServer::Exchange> exchanges = server.getExchanges();
    ASSERT_EQ(exchanges.size(), 1U);
    EXPECT_EQ(exchanges[0].first, 1000U);
    EXPECT_EQ(exchanges[0].last, 70999U);
    EXPECT_EQ(exchanges[0].bytes, 70000U);
}

TEST_F(HttpTransportTest, ResumesARangeFromTheBytesItHolds) {
    const Outcome first = run({.url = url(), .offset = 0, .size = 4096});
    ASSERT_TRUE(first.start);
    const Outcome outcome = run({.url = url(), .offset = 2000, .size = 50000, .held = 30000, .validator = first.start->validator});

    ASSERT_TRUE(outcome.result->isOk()) << outcome.result->getFailure().what();
    ASSERT_TRUE(outcome.start);
    EXPECT_TRUE(outcome.start->resumed);
    EXPECT_EQ(outcome.bytes, slice(32000, 20000));
    const std::vector<test::ContentServer::Exchange> exchanges = server.getExchanges();
    ASSERT_FALSE(exchanges.empty());
    EXPECT_EQ(exchanges.back().first, 32000U);
}

// The server answers the resumed range of a file that changed with the whole new file, which streams from its first byte without a second request.
TEST_F(HttpTransportTest, TakesTheWholeFileWhenTheFileChanged) {
    const Outcome first = run({.url = url(), .offset = 0, .size = 4096});
    ASSERT_TRUE(first.start);
    server.touch("packs/ab/pack.hpak");
    server.clearExchanges();

    const Outcome outcome = run({.url = url(), .offset = 2000, .size = 50000, .fileSize = kFileSize, .held = 30000, .validator = first.start->validator});

    ASSERT_TRUE(outcome.result->isOk()) << outcome.result->getFailure().what();
    ASSERT_TRUE(outcome.start);
    EXPECT_FALSE(outcome.start->resumed);
    EXPECT_TRUE(outcome.start->whole);
    EXPECT_EQ(outcome.bytes, file);
    const std::vector<test::ContentServer::Exchange> exchanges = server.getExchanges();
    ASSERT_EQ(exchanges.size(), 1U);
    EXPECT_EQ(exchanges[0].status, 200);
}

TEST_F(HttpTransportTest, NeverResumesWithoutAValidator) {
    const Outcome outcome = run({.url = url(), .offset = 2000, .size = 50000, .held = 30000});

    ASSERT_TRUE(outcome.result->isOk()) << outcome.result->getFailure().what();
    ASSERT_TRUE(outcome.start);
    EXPECT_FALSE(outcome.start->resumed);
    EXPECT_EQ(outcome.bytes, slice(2000, 50000));
}

// A server may answer a range with the whole file, as a content delivery network does with a file that it has not cached yet, so the whole file streams to the caller, which takes the range out of it.
TEST_F(HttpTransportTest, TakesTheWholeFileThatAServerSendsForARange) {
    server.setIgnoresRanges(true);
    const Outcome outcome = run({.url = url(), .offset = 1000, .size = 2000, .fileSize = kFileSize});

    ASSERT_TRUE(outcome.result->isOk()) << outcome.result->getFailure().what();
    ASSERT_TRUE(outcome.start);
    EXPECT_TRUE(outcome.start->whole);
    EXPECT_EQ(outcome.start->fileSize, kFileSize);
    EXPECT_EQ(outcome.bytes, file);
    ASSERT_EQ(server.getExchanges().size(), 1U);
}

// A whole file of another size than the caller knows is another file, and one shorter than the range cannot hold it.
TEST_F(HttpTransportTest, RefusesAWholeFileOfAnotherSize) {
    server.setIgnoresRanges(true);
    for (const Transport::Request& request : {Transport::Request{.url = url(), .offset = 1000, .size = 2000, .fileSize = kFileSize + 1}, Transport::Request{.url = url(), .offset = kFileSize - 10, .size = 2000}}) {
        const Outcome outcome = run(request);
        ASSERT_FALSE(outcome.result->isOk());
        EXPECT_EQ(outcome.result->getFailure().getCode(), Error::Code::RangeUnsupported);
        EXPECT_TRUE(outcome.bytes.empty());
    }
}

TEST_F(HttpTransportTest, RefusesAnotherRangeThanItAskedFor) {
    server.setShiftsRanges(true);
    const Outcome outcome = run({.url = url(), .offset = 1000, .size = 2000});

    ASSERT_FALSE(outcome.result->isOk());
    EXPECT_EQ(outcome.result->getFailure().getCode(), Error::Code::RangeUnsupported);
    EXPECT_TRUE(outcome.bytes.empty());
}

TEST_F(HttpTransportTest, ReportsTheStatusOfAFailedRequest) {
    server.setStatus("packs/ab/pack.hpak", 503);
    const Outcome missing = run({.url = url("packs/ab/other.hpak"), .offset = 0, .size = 10});
    const Outcome busy = run({.url = url(), .offset = 0, .size = 10});

    ASSERT_FALSE(missing.result->isOk());
    EXPECT_EQ(missing.result->getFailure().getCode(), Error::Code::UnexpectedHttpStatus);
    EXPECT_EQ(missing.result->getFailure().getDetails().httpStatus, 404);
    EXPECT_FALSE(missing.result->getFailure().isRetryable());
    ASSERT_FALSE(busy.result->isOk());
    EXPECT_EQ(busy.result->getFailure().getDetails().httpStatus, 503);
    EXPECT_TRUE(busy.result->getFailure().isRetryable());
}

TEST_F(HttpTransportTest, ReportsADownloadThatEndsEarly) {
    server.dropAfter(10000);
    const Outcome outcome = run({.url = url(), .offset = 0, .size = 100000});

    ASSERT_FALSE(outcome.result->isOk());
    EXPECT_EQ(outcome.result->getFailure().getCode(), Error::Code::UpdateInterrupted);
    EXPECT_TRUE(outcome.result->getFailure().isRetryable());
    EXPECT_EQ(outcome.bytes, slice(0, outcome.bytes.size()));
}

TEST_F(HttpTransportTest, ReportsAServerThatCannotBeReached) {
    const std::string closed = "http://127.0.0.1:" + std::to_string(test::LoopbackServer::findRefusedPort()) + "/pack.hpak";
    const Outcome outcome = run({.url = closed, .offset = 0, .size = 10});

    ASSERT_FALSE(outcome.result->isOk());
    EXPECT_EQ(outcome.result->getFailure().getCode(), Error::Code::NetworkOffline);
    EXPECT_TRUE(outcome.result->getFailure().isRetryable());
}

TEST_F(HttpTransportTest, EndsARequestThatTakesTooLong) {
    server.setStalls(true);
    const Outcome outcome = run({.url = url(), .offset = 0, .size = 10, .timeout = std::chrono::milliseconds(200)});

    ASSERT_FALSE(outcome.result->isOk());
    EXPECT_EQ(outcome.result->getFailure().getCode(), Error::Code::NetworkTimeout);
}

TEST_F(HttpTransportTest, LetsGoOfARequestThatNeverCompletesWhenItEnds) {
    server.setStalls(true);
    const auto sentinel = std::make_shared<int>(0);
    {
        HttpTransport ending(scheduler);
        const std::shared_ptr<Transport::Transfer> transfer = ending.fetch({.url = url()}, {.onComplete = [sentinel](const core::Result<void, Error>&) {}}, {});
        ASSERT_TRUE(test::SchedulerPump::pumpUntil(scheduler, [this] { return server.getAnswering() > 0; }));
        transfer->cancel();
    }
    server.setStalls(false);
    EXPECT_EQ(sentinel.use_count(), 1) << "The callbacks of the request end with the transport.";
}

TEST_F(HttpTransportTest, CancelsFromAnotherThread) {
    server.setStalls(true);
    Outcome outcome;
    const std::shared_ptr<Transport::Transfer> transfer = fetch({.url = url(), .offset = 0, .size = 10}, outcome);
    EXPECT_TRUE(transfer->isActive());
    std::thread([transfer] { transfer->cancel(); }).join();

    ASSERT_TRUE(test::SchedulerPump::pumpUntil(scheduler, [&outcome] { return outcome.result.has_value(); }));
    ASSERT_FALSE(outcome.result->isOk());
    EXPECT_EQ(outcome.result->getFailure().getCode(), Error::Code::NetworkCancelled);
    EXPECT_FALSE(transfer->isActive());
}

// A request whose owner ends stops at once and never calls back, so nothing reaches an owner that is gone.
TEST_F(HttpTransportTest, StopsARequestWhoseOwnerEnds) {
    server.setStalls(true);
    Outcome outcome;
    core::LifetimeSource owner;
    const std::shared_ptr<Transport::Transfer> transfer = fetch({.url = url(), .offset = 0, .size = 10}, outcome, owner.getLifetime());
    ASSERT_TRUE(test::SchedulerPump::pumpUntil(scheduler, [this] { return server.getAnswering() > 0; }));

    owner.end();
    ASSERT_TRUE(test::SchedulerPump::pumpUntil(scheduler, [&transfer] { return !transfer->isActive(); }));
    server.setStalls(false);
    EXPECT_FALSE(outcome.result.has_value());
    EXPECT_FALSE(outcome.start);
}

TEST_F(HttpTransportTest, GrowsTheDeadlineWithTheBytes) {
    EXPECT_LT(Transport::getTimeout(1024), Transport::getTimeout(std::uint64_t{64} << 20));
    EXPECT_GE(Transport::getTimeout(0), std::chrono::seconds(30));
}

TEST(RangePlannerTest, JoinsRecordsThatLieCloseTogether) {
    const std::vector<RangePlanner::Span> records = {{160, 1000}, {1200, 500}, {1800, 300}};
    const std::vector<RangePlanner::Range> ranges = RangePlanner::plan(records);

    ASSERT_EQ(ranges.size(), 1U);
    EXPECT_EQ(ranges[0].offset, 160U);
    EXPECT_EQ(ranges[0].size, 1940U);
    EXPECT_EQ(ranges[0].count, 3U);
}

TEST(RangePlannerTest, SplitsAtLargeGapsAndAtTheLimitOfARequest) {
    constexpr std::uint64_t kChunk = 4 * 1024 * 1024;
    const std::vector<RangePlanner::Span> records = {{160, 100}, {160 + RangePlanner::kMaximumGap + 200, 100}, {kChunk, kChunk}, {2 * kChunk, kChunk}, {3 * kChunk, kChunk}, {4 * kChunk, kChunk}, {5 * kChunk, kChunk}};
    const std::vector<RangePlanner::Range> ranges = RangePlanner::plan(records);

    ASSERT_EQ(ranges.size(), 4U);
    EXPECT_EQ(ranges[0].count, 1U);
    EXPECT_EQ(ranges[1].first, 1U);
    EXPECT_EQ(ranges[2].first, 2U);
    EXPECT_EQ(ranges[2].count, 4U);
    EXPECT_EQ(ranges[2].size, RangePlanner::kMaximumRange);
    EXPECT_EQ(ranges[3].first, 6U);
}

} // namespace haylen::content
