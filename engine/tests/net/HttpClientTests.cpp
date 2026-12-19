#include <gtest/gtest.h>

#include <Poco/Net/ServerSocket.h>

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
#include "haylen/net/HttpClient.hpp"
#include "support/ContentServer.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestFiles.hpp"

namespace haylen::net {

class HttpClientTest : public ::testing::Test {
  protected:
    static constexpr std::size_t kFileSize = 300 * 1024;
    static constexpr std::string_view kHint = "The project lacks network access.";

    struct Outcome {
        std::optional<HttpClient::Head> head;
        std::string body;
        std::vector<HttpClient::Progress> progress;
        std::optional<HttpClient::Failure> failure;
        bool done = false;
    };

    HttpClientTest() {
        const std::vector<std::uint8_t> bytes = test::TestFiles::randomBytes(kFileSize, 7);
        file.assign(bytes.begin(), bytes.end());
        folder.write("files/data.bin", file);
    }

    HttpClient::Transfer stream(HttpClient::Request request, Outcome& outcome, HttpClient::Options options = {}) {
        // clang-format off
        return client.stream(std::move(request), {
            .onHead = [&outcome](const HttpClient::Head& head) { outcome.head = head; },
            .onChunk = [&outcome](std::string_view chunk) { outcome.body.append(chunk); },
            .onProgress = [&outcome](const HttpClient::Progress& progress) { outcome.progress.push_back(progress); },
            .onComplete = [&outcome](std::optional<HttpClient::Failure> failure) {
                outcome.failure = std::move(failure);
                outcome.done = true;
            },
        }, std::move(options));
        // clang-format on
    }

    Outcome run(HttpClient::Request request) {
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
    HttpClient client{jobs, std::string(kHint)};
};

TEST_F(HttpClientTest, SendsARequestAndAnswersTheWholeResponse) {
    std::optional<HttpClient::Result> result;
    client.send({.url = url()}, [&result](HttpClient::Result value) { result = std::move(value); });

    ASSERT_TRUE(pumpUntil([&result] { return result.has_value(); }));
    ASSERT_FALSE(result->failure) << result->failure->message;
    ASSERT_TRUE(result->response);
    EXPECT_EQ(result->response->head.status, 200);
    EXPECT_TRUE(result->response->head.isOk());
    EXPECT_EQ(result->response->head.contentLength, kFileSize);
    EXPECT_EQ(result->response->body, file);
}

TEST_F(HttpClientTest, StreamsTheBodyInPiecesAfterTheHead) {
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
TEST_F(HttpClientTest, AnswersAStatusOfAnErrorAsAResponse) {
    server.setStatus("files/data.bin", 404);
    std::optional<HttpClient::Result> result;
    client.send({.url = url()}, [&result](HttpClient::Result value) { result = std::move(value); });

    ASSERT_TRUE(pumpUntil([&result] { return result.has_value(); }));
    ASSERT_FALSE(result->failure) << result->failure->message;
    ASSERT_TRUE(result->response);
    EXPECT_EQ(result->response->head.status, 404);
    EXPECT_FALSE(result->response->head.isOk());
}

TEST_F(HttpClientTest, ReportsAServerThatCannotBeReachedWithTheHint) {
    std::string closed;
    {
        const Poco::Net::ServerSocket socket(Poco::Net::SocketAddress("127.0.0.1", 0));
        closed = "http://127.0.0.1:" + std::to_string(socket.address().port()) + "/data.bin";
    }
    const Outcome outcome = run({.url = closed});

    ASSERT_TRUE(outcome.failure);
    EXPECT_EQ(outcome.failure->code, HttpClient::Failure::Code::Offline);
    EXPECT_TRUE(outcome.failure->message.ends_with(kHint)) << outcome.failure->message;
}

TEST_F(HttpClientTest, ReportsAConnectionThatEndsDuringTheBody) {
    server.dropAfter(10000);
    const Outcome outcome = run({.url = url()});

    ASSERT_TRUE(outcome.failure);
    EXPECT_EQ(outcome.failure->code, HttpClient::Failure::Code::Interrupted);
    EXPECT_EQ(outcome.body, file.substr(0, outcome.body.size()));
}

TEST_F(HttpClientTest, EndsARequestThatTakesLongerThanItsTimeout) {
    server.setStalls(true);
    const Outcome outcome = run({.url = url(), .timeout = std::chrono::milliseconds(200)});

    ASSERT_TRUE(outcome.failure);
    EXPECT_EQ(outcome.failure->code, HttpClient::Failure::Code::Timeout);
}

TEST_F(HttpClientTest, RefusesABodyLargerThanTheRequestTakes) {
    const Outcome outcome = run({.url = url(), .maxResponseBytes = 1024});

    ASSERT_TRUE(outcome.failure);
    EXPECT_EQ(outcome.failure->code, HttpClient::Failure::Code::TooLarge);
}

TEST_F(HttpClientTest, RefusesATimeoutThatIsNotLongerThanZero) {
    const Outcome outcome = run({.url = url(), .timeout = std::chrono::milliseconds(0)});

    ASSERT_TRUE(outcome.failure);
    EXPECT_EQ(outcome.failure->code, HttpClient::Failure::Code::Invalid);
    EXPECT_TRUE(server.getExchanges().empty());
}

TEST_F(HttpClientTest, CancelsFromAnotherThread) {
    server.setStalls(true);
    Outcome outcome;
    const HttpClient::Transfer transfer = stream({.url = url()}, outcome);
    EXPECT_TRUE(transfer.isActive());
    std::thread([transfer] { transfer.cancel(); }).join();

    ASSERT_TRUE(pumpUntil([&outcome] { return outcome.done; }));
    ASSERT_TRUE(outcome.failure);
    EXPECT_EQ(outcome.failure->code, HttpClient::Failure::Code::Cancelled);
    EXPECT_FALSE(transfer.isActive());
}

TEST_F(HttpClientTest, StopsARequestWhoseOwnerEndedWithoutCallingIt) {
    server.setDelay(200);
    core::LifetimeSource owner;
    Outcome outcome;
    const HttpClient::Transfer transfer = stream({.url = url()}, outcome, {.owner = owner.getLifetime()});
    owner.end();

    ASSERT_TRUE(pumpUntil([&transfer] { return !transfer.isActive(); }));
    EXPECT_FALSE(outcome.head);
    EXPECT_TRUE(outcome.body.empty());
    EXPECT_FALSE(outcome.done);
}

// A completion of the app that throws reaches the engine as an error instead of a line of the log.
TEST_F(HttpClientTest, ReportsACompletionThatThrowsToTheEngine) {
    bool called = false;
    // clang-format off
    client.send({.url = url()}, [&called](const HttpClient::Result&) {
        called = true;
        throw std::runtime_error("The completion failed on purpose.");
    });
    // clang-format on

    ASSERT_TRUE(pumpUntil([&called] { return called; }));
    ASSERT_EQ(errors.size(), 1U);
    EXPECT_NE(errors[0].find("The completion failed on purpose."), std::string::npos);
}

TEST_F(HttpClientTest, LetsGoOfTheCallbacksOfARequestThatNeverCompletesWhenItEnds) {
    server.setStalls(true);
    const auto sentinel = std::make_shared<int>(0);
    {
        HttpClient ending(jobs);
        const HttpClient::Transfer transfer = ending.stream({.url = url()}, {.onComplete = [sentinel](std::optional<HttpClient::Failure>) {}});
        ASSERT_TRUE(pumpUntil([this] { return server.getAnswering() > 0; }));
        transfer.cancel();
    }
    server.setStalls(false);
    EXPECT_EQ(sentinel.use_count(), 1) << "The callbacks of the request end with the client.";
}

} // namespace haylen::net
