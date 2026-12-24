#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/net/Http.hpp"
#include "support/ContentServer.hpp"
#include "support/LoopbackServer.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestFiles.hpp"

namespace haylen::net {

class HttpTest : public ::testing::Test {
  protected:
    static constexpr std::size_t kFileSize = 300 * 1024;
    static constexpr std::string_view kHint = "The project lacks network access.";

    struct Outcome {
        std::optional<Http::Head> head;
        std::string body;
        std::vector<Http::Progress> progress;
        std::optional<Http::Failure> failure;
        bool done = false;
    };

    // Rewrites the address of every request to the file and asks for its first bytes, answers it with a body of its own while `cached` holds one, or throws while `failure` holds a sentence, and keeps what it heard.
    class Interceptor final : public Http::Interceptor {
      public:
        explicit Interceptor(std::string target) : address(std::move(target)) {}

        [[nodiscard]] std::optional<Http::Response> prepare(std::uint64_t number, Http::Request& request) override {
            numbers.push_back(number);
            if (!failure.empty()) {
                throw std::runtime_error(failure);
            }

            if (!cached.empty()) {
                return Http::Response{.head = {.status = 200, .url = request.url}, .body = cached};
            }

            request.url = address;
            request.headers.emplace_back("Range", "bytes=0-9");
            return std::nullopt;
        }

        void complete(const Http::Request& request, const Http::Result& result) override {
            completed.push_back(request);
            results.push_back(result);
        }

        std::string address;
        std::string cached;
        std::string failure;
        std::vector<std::uint64_t> numbers;
        std::vector<Http::Request> completed;
        std::vector<Http::Result> results;
    };

    HttpTest() {
        const std::vector<std::uint8_t> bytes = test::TestFiles::randomBytes(kFileSize, 7);
        file.assign(bytes.begin(), bytes.end());
        folder.write("files/data.bin", file);
    }

    Http::Transfer stream(Http::Request request, Outcome& outcome, Http::Options options = {}) {
        // clang-format off
        return client.stream(std::move(request), {
            .onHead = [&outcome](const Http::Head& head) { outcome.head = head; },
            .onChunk = [&outcome](std::string_view chunk) { outcome.body.append(chunk); },
            .onProgress = [&outcome](const Http::Progress& progress) { outcome.progress.push_back(progress); },
            .onComplete = [&outcome](const core::Result<void, Http::Failure>& result) {
                outcome.failure = result.isOk() ? std::nullopt : std::optional(result.getFailure());
                outcome.done = true;
            },
        }, std::move(options));
        // clang-format on
    }

    Outcome run(Http::Request request) {
        Outcome outcome;
        stream(std::move(request), outcome);
        if (!pumpUntil([&outcome] { return outcome.done; })) {
            throw std::runtime_error("The request never ended.");
        }

        return outcome;
    }

    bool pumpUntil(const std::function<bool()>& condition, std::chrono::milliseconds timeout = std::chrono::seconds(10)) {
        const auto deadline = std::chrono::steady_clock::now() + timeout;
        while (!condition()) {
            if (std::chrono::steady_clock::now() > deadline) {
                return false;
            }

            jobs.poll(std::chrono::milliseconds(5));
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        return true;
    }

    [[nodiscard]] std::string url(const std::string& path = "files/data.bin") const {
        return server.getUrl() + path;
    }

    test::TemporaryDirectory folder;
    std::string file;
    test::ContentServer server{folder.getPath()};
    std::vector<std::string> errors;
    core::JobSystem jobs{[this](const std::string& error) { errors.push_back(error); }};
    Http client{jobs, std::string(kHint)};
};

TEST_F(HttpTest, SendsARequestAndAnswersTheWholeResponse) {
    std::optional<Http::Result> result;
    client.send({.url = url()}, [&result](Http::Result value) { result = std::move(value); });

    ASSERT_TRUE(pumpUntil([&result] { return result.has_value(); }));
    ASSERT_TRUE(result->isOk()) << result->getFailure().message;
    EXPECT_EQ(result->getValue().head.status, 200);
    EXPECT_TRUE(result->getValue().head.isOk());
    EXPECT_EQ(result->getValue().head.contentLength, kFileSize);
    EXPECT_EQ(result->getValue().body, file);
}

TEST_F(HttpTest, StreamsTheBodyInPiecesAfterTheHead) {
    const Outcome outcome = run({.url = url()});

    ASSERT_FALSE(outcome.failure) << outcome.failure->message;
    ASSERT_TRUE(outcome.head);
    EXPECT_EQ(outcome.head->status, 200);
    EXPECT_TRUE(outcome.head->findHeader("CONTENT-LENGTH"));
    EXPECT_EQ(outcome.body, file);
    ASSERT_FALSE(outcome.progress.empty());
    EXPECT_EQ(outcome.progress.back().received, kFileSize);
    EXPECT_EQ(outcome.progress.back().total, kFileSize);
}

// A status of an error is still a response, which the app reads, and never a failure of the request.
TEST_F(HttpTest, AnswersAStatusOfAnErrorAsAResponse) {
    server.setStatus("files/data.bin", 404);
    std::optional<Http::Result> result;
    client.send({.url = url()}, [&result](Http::Result value) { result = std::move(value); });

    ASSERT_TRUE(pumpUntil([&result] { return result.has_value(); }));
    ASSERT_TRUE(result->isOk()) << result->getFailure().message;
    EXPECT_EQ(result->getValue().head.status, 404);
    EXPECT_FALSE(result->getValue().head.isOk());
}

TEST_F(HttpTest, ReportsAServerThatCannotBeReachedWithTheHint) {
    const std::string closed = "http://127.0.0.1:" + std::to_string(test::LoopbackServer::findRefusedPort()) + "/data.bin";
    const Outcome outcome = run({.url = closed});

    ASSERT_TRUE(outcome.failure);
    EXPECT_EQ(outcome.failure->code, Http::Failure::Code::Offline);
    EXPECT_TRUE(outcome.failure->message.ends_with(kHint)) << outcome.failure->message;
}

TEST_F(HttpTest, ReportsAConnectionThatEndsDuringTheBody) {
    server.dropAfter(10000);
    const Outcome outcome = run({.url = url()});

    ASSERT_TRUE(outcome.failure);
    EXPECT_EQ(outcome.failure->code, Http::Failure::Code::Interrupted);
    EXPECT_EQ(outcome.body, file.substr(0, outcome.body.size()));
}

TEST_F(HttpTest, EndsARequestThatTakesLongerThanItsTimeout) {
    server.setStalls(true);
    const Outcome outcome = run({.url = url(), .timeout = std::chrono::milliseconds(200)});

    ASSERT_TRUE(outcome.failure);
    EXPECT_EQ(outcome.failure->code, Http::Failure::Code::Timeout);
}

TEST_F(HttpTest, RefusesABodyLargerThanTheRequestTakes) {
    const Outcome outcome = run({.url = url(), .maxResponseBytes = 1024});

    ASSERT_TRUE(outcome.failure);
    EXPECT_EQ(outcome.failure->code, Http::Failure::Code::TooLarge);
}

TEST_F(HttpTest, RefusesATimeoutThatIsNotLongerThanZero) {
    const Outcome outcome = run({.url = url(), .timeout = std::chrono::milliseconds(0)});

    ASSERT_TRUE(outcome.failure);
    EXPECT_EQ(outcome.failure->code, Http::Failure::Code::Invalid);
    EXPECT_TRUE(server.getExchanges().empty());
}

TEST_F(HttpTest, CancelsFromAnotherThread) {
    server.setStalls(true);
    Outcome outcome;
    const Http::Transfer transfer = stream({.url = url()}, outcome);
    EXPECT_TRUE(transfer.isActive());
    std::thread([transfer] { transfer.cancel(); }).join();

    ASSERT_TRUE(pumpUntil([&outcome] { return outcome.done; }));
    ASSERT_TRUE(outcome.failure);
    EXPECT_EQ(outcome.failure->code, Http::Failure::Code::Cancelled);
    EXPECT_FALSE(transfer.isActive());
}

TEST_F(HttpTest, StopsARequestWhoseOwnerEndedWithoutCallingIt) {
    server.setDelay(200);
    core::LifetimeSource owner;
    Outcome outcome;
    const Http::Transfer transfer = stream({.url = url()}, outcome, {.owner = owner.getLifetime()});
    owner.end();

    ASSERT_TRUE(pumpUntil([&transfer] { return !transfer.isActive(); }));
    EXPECT_FALSE(outcome.head);
    EXPECT_TRUE(outcome.body.empty());
    EXPECT_FALSE(outcome.done);
}

// A completion of the app that throws reaches the engine as an error instead of a line of the log.
TEST_F(HttpTest, ReportsACompletionThatThrowsToTheEngine) {
    bool called = false;
    // clang-format off
    client.send({.url = url()}, [&called](const Http::Result&) {
        called = true;
        throw std::runtime_error("The completion failed on purpose.");
    });
    // clang-format on

    ASSERT_TRUE(pumpUntil([&called] { return called; }));
    ASSERT_EQ(errors.size(), 1U);
    EXPECT_NE(errors[0].find("The completion failed on purpose."), std::string::npos);
}

TEST_F(HttpTest, LetsGoOfTheCallbacksOfARequestThatNeverCompletesWhenItEnds) {
    server.setStalls(true);
    const auto sentinel = std::make_shared<int>(0);
    {
        Http ending(jobs);
        const Http::Transfer transfer = ending.stream({.url = url()}, {.onComplete = [sentinel](const core::Result<void, Http::Failure>&) {}});
        ASSERT_TRUE(pumpUntil([this] { return server.getAnswering() > 0; }));
        transfer.cancel();
    }
    server.setStalls(false);
    EXPECT_EQ(sentinel.use_count(), 1) << "The callbacks of the request end with the client.";
}

// An interceptor changes the address and the headers of a request before it leaves, and hears how the request ended as it left.
TEST_F(HttpTest, PassesEveryRequestThroughItsInterceptorsBeforeItLeaves) {
    const auto interceptor = std::make_shared<Interceptor>(url());
    core::LifetimeSource owner;
    client.addInterceptor(interceptor, owner.getLifetime());

    std::optional<Http::Result> result;
    const Http::Transfer transfer = client.send({.url = url("files/missing.bin")}, [&result](Http::Result value) { result = std::move(value); });
    ASSERT_TRUE(pumpUntil([&result, &interceptor] { return result.has_value() && !interceptor->results.empty(); }));
    ASSERT_TRUE(result->isOk()) << result->getFailure().message;
    EXPECT_EQ(result->getValue().head.status, 206);
    EXPECT_EQ(result->getValue().body, file.substr(0, 10));
    EXPECT_EQ(interceptor->numbers, std::vector<std::uint64_t>{transfer.getNumber()});

    ASSERT_EQ(interceptor->completed.size(), 1U);
    EXPECT_EQ(interceptor->completed[0].url, url());
    EXPECT_EQ(interceptor->completed[0].headers, (Http::Headers{{"Range", "bytes=0-9"}}));
    EXPECT_EQ(interceptor->results[0].getValue().head.status, 206);

    owner.end();
    const Outcome outcome = run({.url = url()});
    EXPECT_EQ(outcome.body, file);
    EXPECT_EQ(interceptor->numbers.size(), 1U);
}

// A response of an interceptor, such as one from a cache, answers the request without the server and without the interceptors after it.
TEST_F(HttpTest, AnswersARequestFromAnInterceptorWithoutTheServer) {
    const auto cache = std::make_shared<Interceptor>(url());
    cache->cached = "From the cache.";
    const auto after = std::make_shared<Interceptor>(url());
    core::LifetimeSource owner;
    client.addInterceptor(cache, owner.getLifetime());
    client.addInterceptor(after, owner.getLifetime());

    const Outcome outcome = run({.url = url()});
    ASSERT_FALSE(outcome.failure) << outcome.failure->message;
    ASSERT_TRUE(outcome.head);
    EXPECT_EQ(outcome.head->status, 200);
    EXPECT_EQ(outcome.body, "From the cache.");
    EXPECT_TRUE(after->numbers.empty());
    EXPECT_TRUE(server.getExchanges().empty());
}

TEST_F(HttpTest, FailsARequestWhoseInterceptorThrowsWithTheCodeOfACallback) {
    const auto interceptor = std::make_shared<Interceptor>(url());
    interceptor->failure = "The sign-in has no token.";
    core::LifetimeSource owner;
    client.addInterceptor(interceptor, owner.getLifetime());

    const Outcome outcome = run({.url = url()});
    ASSERT_TRUE(outcome.failure);
    EXPECT_EQ(outcome.failure->code, Http::Failure::Code::Callback);
    EXPECT_NE(outcome.failure->message.find("The sign-in has no token."), std::string::npos);
    EXPECT_TRUE(server.getExchanges().empty());
}

// A request leaves only once its interceptors prepared it, and one that nobody waits for by then never leaves nor takes the answer of a cache.
TEST_F(HttpTest, StopsARequestThatEndsBeforeItsInterceptorsPreparedIt) {
    const auto cache = std::make_shared<Interceptor>(url());
    cache->cached = "From the cache.";
    core::LifetimeSource owner;
    client.addInterceptor(cache, owner.getLifetime());

    Outcome cancelled;
    stream({.url = url()}, cancelled).cancel();
    core::LifetimeSource scene;
    Outcome ownerless;
    const Http::Transfer transfer = stream({.url = url()}, ownerless, {.owner = scene.getLifetime()});
    scene.end();

    ASSERT_TRUE(pumpUntil([&cancelled, &transfer] { return cancelled.done && !transfer.isActive(); }));
    ASSERT_TRUE(cancelled.failure);
    EXPECT_EQ(cancelled.failure->code, Http::Failure::Code::Cancelled);
    EXPECT_TRUE(cancelled.body.empty());
    EXPECT_FALSE(ownerless.done);
    EXPECT_TRUE(cache->numbers.empty());
    EXPECT_TRUE(server.getExchanges().empty());
}

} // namespace haylen::net
