#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "KeysPlugin.h"
#include "haylen/content/TransferClient.hpp"
#include "haylen/content/TransportClient.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/net/Http.hpp"
#include "haylen/net/HttpClient.hpp"
#include "haylen/net/HttpInterceptorProvider.hpp"
#include "haylen/net/HttpInterceptorsClient.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "support/ContentServer.hpp"
#include "support/EngineFixture.hpp"
#include "support/TemporaryDirectory.hpp"

namespace haylen::net {

// Plugins send requests through the service `haylen.net.Http` and add the interceptors of `haylen.net.HttpInterceptors`, which change, answer and hear every request of the client of the engine.
class HttpServiceTest : public ::testing::Test {
  protected:
    // What a request of the service ended with, copied out of the answer, which lives only while its callback runs.
    struct Outcome {
        HttpClient::Failure failure = HttpClient::Failure::None;
        std::int32_t status = 0;
        std::string body;
        std::string message;
    };

    // Asks for the first bytes of every request, answers it with a body of its own while `cached` holds one or changes nothing while it only `listens`, and keeps what it heard. It takes the requests of the content with `content`.
    class Interceptor final : public HttpInterceptorProvider {
      public:
        explicit Interceptor(HttpClient service) : http(service) {}

        void prepare(HaylenHandle request, const HttpClient::Request& info) override {
            prepared.emplace_back(info.url);
            preparedHeaders = info.headers;
            if (listens) {
                return;
            }

            if (!cached.empty()) {
                http.answer(request, {.status = 200, .url = info.url, .headers = core::Variant::fromList({}), .body = std::as_bytes(std::span(cached)), .next = nullptr});
                return;
            }

            http.setHeader(request, "Range", "bytes=0-9");
        }

        void complete(const HttpClient::Request& info, const HttpClient::Answer& answer) override {
            completedHeaders = info.headers;
            completedStatus = answer.response.status;
            completedFailure = answer.failure;
            completedBytes = answer.response.body.size();
        }

        [[nodiscard]] bool hearsContent() noexcept override {
            return content;
        }

        HttpClient http;
        std::string cached;
        bool listens = false;
        bool content = false;
        std::vector<std::string> prepared;
        core::Variant preparedHeaders;
        core::Variant completedHeaders;
        HttpClient::Failure completedFailure = HttpClient::Failure::None;
        std::int32_t completedStatus = 0;
        std::size_t completedBytes = 0;
    };

    HttpServiceTest() {
        served.write("files/data.bin", "0123456789abcdefghij");
        fixture.frames(1);
    }

    [[nodiscard]] HttpClient getHttp() {
        return fixture.engine().getClient<HttpClient>();
    }

    [[nodiscard]] HaylenOwner addInterceptor(Interceptor& interceptor) {
        const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
        fixture.engine().getClient<HttpInterceptorsClient>().add("test.Signer", interceptor.getClient(), owner);
        return owner;
    }

    // The plugin of C that holds every request, once `startKeys` told it to, until the key of an address arrives.
    [[nodiscard]] HaylenObject getKeys() {
        return fixture.engine().findObject(core::Names::intern(TEST_KEYS_SERVICE));
    }
    void startKeys(const std::string& address, double seconds) {
        const HaylenObject keys = getKeys();
        ASSERT_EQ(static_cast<const TestKeysTable*>(keys.table)->start(keys.self, core::ContractValues::toC(address), seconds, nullptr), HAYLEN_RESULT_OK);
    }
    [[nodiscard]] HaylenResult releaseKeys() {
        const HaylenObject keys = getKeys();
        return static_cast<const TestKeysTable*>(keys.table)->release(keys.self, nullptr);
    }
    [[nodiscard]] HaylenResult changeWithKeys() {
        const HaylenObject keys = getKeys();
        return static_cast<const TestKeysTable*>(keys.table)->change(keys.self, nullptr);
    }

    // Sends a request through the service and plays frames until it answers.
    [[nodiscard]] std::optional<Outcome> send(std::string_view url, bool confidential = false) {
        std::optional<Outcome> outcome;
        // clang-format off
        std::function<void(const HttpClient::Answer&)> done = [&outcome](const HttpClient::Answer& answer) {
            const auto* bytes = reinterpret_cast<const char*>(answer.response.body.data());
            outcome = Outcome{.failure = answer.failure, .status = answer.response.status, .body = std::string(bytes, answer.response.body.size()), .message = std::string(answer.message)};
        };
        // clang-format on
        static_cast<void>(getHttp().send({.method = "GET", .url = url, .headers = core::Variant(), .body = {}, .timeout = 10.0F, .maxResponseBytes = 1024, .confidential = confidential, .next = nullptr}, {}, core::ContractCallback::make(std::move(done))));
        if (!fixture.frameUntil([&outcome] { return outcome.has_value(); })) {
            ADD_FAILURE() << "The request never answered.";
        }

        return outcome;
    }

    // Downloads the file through the transport of the content and plays frames until it ends, and answers the bytes that arrived.
    [[nodiscard]] std::size_t download() {
        std::optional<bool> completed;
        std::size_t bytes = 0;
        // clang-format off
        const content::TransferClient transfer = fixture.engine().getClient<content::TransportClient>().fetch({.url = url(), .maxSize = 1024, .timeout = 10.0}, core::ContractCallback::make<content::TransportClient::Event>([&](const content::TransportClient::Event& event) {
            bytes += event.data.size();
            if (event.kind == content::TransportClient::EventKind::Completed || event.kind == content::TransportClient::EventKind::Failed) {
                completed = event.kind == content::TransportClient::EventKind::Completed;
            }
        }));
        // clang-format on
        EXPECT_TRUE(fixture.frameUntil([&completed] { return completed.has_value(); }));
        EXPECT_TRUE(completed.value_or(false));
        transfer.release();
        return bytes;
    }

    [[nodiscard]] std::string url() const {
        return server.getUrl() + "files/data.bin";
    }

    test::TemporaryDirectory served;
    test::ContentServer server{served.getPath()};
    test::EngineFixture fixture{{}, nullptr, {.appPlugins = {{.id = "c-keys", .entry = &haylen_plugin_c_keys}}}};
    core::LifetimesClient lifetimes = fixture.engine().getClient<core::LifetimesClient>();
};

TEST_F(HttpServiceTest, ChangesTheRequestsOfTheEngineThroughAnInterceptorOfAPlugin) {
    Interceptor interceptor(getHttp());
    static_cast<void>(addInterceptor(interceptor));

    const std::optional<Outcome> outcome = send(url());
    ASSERT_TRUE(outcome);
    EXPECT_EQ(outcome->failure, HttpClient::Failure::None);
    EXPECT_EQ(outcome->status, 206);
    EXPECT_EQ(outcome->body, "0123456789");
    EXPECT_EQ(interceptor.prepared, std::vector<std::string>{url()});

    ASSERT_TRUE(fixture.frameUntil([&interceptor] { return interceptor.completedStatus != 0; }));
    EXPECT_EQ(interceptor.completedStatus, 206);
    const core::Variant range = core::Variant::fromList({core::Variant::fromString("Range"), core::Variant::fromString("bytes=0-9")});
    EXPECT_EQ(interceptor.completedHeaders, core::Variant::fromList({range}));
}

TEST_F(HttpServiceTest, AnswersARequestFromAnInterceptorWithoutTheServer) {
    Interceptor interceptor(getHttp());
    interceptor.cached = "From the cache.";
    static_cast<void>(addInterceptor(interceptor));

    const std::optional<Outcome> outcome = send(url());
    ASSERT_TRUE(outcome);
    EXPECT_EQ(outcome->status, 200);
    EXPECT_EQ(outcome->body, "From the cache.");
    EXPECT_TRUE(server.getExchanges().empty());
}

TEST_F(HttpServiceTest, StopsInterceptingOnceTheOwnerOfTheInterceptorEnds) {
    Interceptor interceptor(getHttp());
    lifetimes.end(addInterceptor(interceptor));

    const std::optional<Outcome> outcome = send(url());
    ASSERT_TRUE(outcome);
    EXPECT_EQ(outcome->status, 200);
    EXPECT_EQ(outcome->body, "0123456789abcdefghij");
    EXPECT_TRUE(interceptor.prepared.empty());
}

// A plugin may free its interceptor once its owner ended, also while a request that the interceptor prepared is on its way.
TEST_F(HttpServiceTest, AnInterceptorWhoseOwnerEndedHearsNoEndOfTheRequestsItPrepared) {
    Interceptor interceptor(getHttp());
    const HaylenOwner owner = addInterceptor(interceptor);
    bool answered = false;
    std::function<void(const HttpClient::Answer&)> done = [&answered](const HttpClient::Answer&) { answered = true; };
    static_cast<void>(getHttp().send({.method = "GET", .url = url(), .timeout = 10.0F, .maxResponseBytes = 1024}, {}, core::ContractCallback::make(std::move(done))));
    ASSERT_TRUE(fixture.frameUntil([&interceptor] { return !interceptor.prepared.empty(); }));

    lifetimes.end(owner);
    ASSERT_TRUE(fixture.frameUntil([&answered] { return answered; }));
    fixture.frames(3);
    EXPECT_EQ(interceptor.completedStatus, 0);
}

// The answer of a request never reaches a plugin that stopped, whose owners ended.
TEST_F(HttpServiceTest, ARequestEndsWithoutAnAnswerOnceItsOwnerEnds) {
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    std::function<void(const HttpClient::Answer&)> done = [](const HttpClient::Answer&) { ADD_FAILURE() << "The request answered after its owner ended."; };
    static_cast<void>(getHttp().send({.method = "GET", .url = url(), .timeout = 10.0F, .maxResponseBytes = 1024}, {.owner = owner}, core::ContractCallback::make(std::move(done))));
    lifetimes.end(owner);

    const std::optional<Outcome> later = send(url());
    ASSERT_TRUE(later);
    EXPECT_EQ(later->status, 200);
}

// A request that carries a secret, such as one that fetches a content key, reaches its server and its caller alone.
TEST_F(HttpServiceTest, KeepsAConfidentialRequestFromTheInterceptors) {
    Interceptor interceptor(getHttp());
    static_cast<void>(addInterceptor(interceptor));

    const std::optional<Outcome> outcome = send(url(), true);
    ASSERT_TRUE(outcome);
    EXPECT_EQ(outcome->status, 200);
    EXPECT_EQ(outcome->body, "0123456789abcdefghij");
    static_cast<void>(send(url()));
    EXPECT_EQ(interceptor.prepared.size(), 1U);
}

// A sign-in of the app never travels to the server of the content, so an interceptor takes the downloads of the content only when it asks for them, and it never hears their bytes.
TEST_F(HttpServiceTest, HearsTheDownloadsOfTheContentOnlyWhenItAsksForThem) {
    Interceptor interceptor(getHttp());
    interceptor.listens = true;
    static_cast<void>(addInterceptor(interceptor));

    EXPECT_EQ(download(), 20U);
    EXPECT_TRUE(interceptor.prepared.empty());

    interceptor.content = true;
    EXPECT_EQ(download(), 20U);
    EXPECT_EQ(interceptor.prepared, std::vector<std::string>{url()});
    ASSERT_TRUE(fixture.frameUntil([&interceptor] { return interceptor.completedStatus != 0; }));
    EXPECT_EQ(interceptor.completedStatus, 200);
    EXPECT_EQ(interceptor.completedBytes, 0U);
}

// A plugin of C holds a request until the key that it renews arrives, and the interceptor after it sees the request with the key.
TEST_F(HttpServiceTest, ARequestWaitsForTheKeyThatAPluginOfCRenews) {
    served.write("files/key.txt", "bytes=0-4");
    startKeys(server.getUrl() + "files/key.txt", 10.0);
    Interceptor later(getHttp());
    later.listens = true;
    static_cast<void>(addInterceptor(later));

    const std::optional<Outcome> outcome = send(url());
    ASSERT_TRUE(outcome);
    EXPECT_EQ(outcome->message, "");
    EXPECT_EQ(outcome->status, 206);
    EXPECT_EQ(outcome->body, "01234");
    EXPECT_EQ(later.preparedHeaders, core::Variant::fromList({core::Variant::fromList({core::Variant::fromString("Range"), core::Variant::fromString("bytes=0-4")})}));
    EXPECT_EQ(releaseKeys(), HAYLEN_RESULT_STALE);
    EXPECT_EQ(changeWithKeys(), HAYLEN_RESULT_STALE);
}

// A request never leaves without what it waited for: the time of the hold ends it with the interceptor, the reason and the time.
TEST_F(HttpServiceTest, ARequestThatIsHeldTooLongEndsWithAClearFailure) {
    startKeys("", 0.05);
    const std::optional<Outcome> outcome = send(url());
    ASSERT_TRUE(outcome);
    EXPECT_EQ(outcome->failure, HttpClient::Failure::Timeout);
    EXPECT_EQ(outcome->message, "The request to \"" + url() + "\" never left, since the interceptor \"c-keys.Renewal\" held it for 0.05 seconds and did not release it. It waited for: a new key of the player.");
    EXPECT_TRUE(server.getExchanges().empty());
    EXPECT_EQ(releaseKeys(), HAYLEN_RESULT_STALE);
}

// The cancellation of a request ends its holds, and the interceptors that saw it hear its end.
TEST_F(HttpServiceTest, ACancelledRequestEndsItsHolds) {
    Interceptor first(getHttp());
    first.listens = true;
    static_cast<void>(addInterceptor(first));
    startKeys("", 10.0);

    HttpClient::Failure failure = HttpClient::Failure::None;
    std::function<void(const HttpClient::Answer&)> done = [&failure](const HttpClient::Answer& answer) { failure = answer.failure; };
    const HaylenHandle request = getHttp().send({.method = "GET", .url = url(), .timeout = 10.0F, .maxResponseBytes = 1024}, {}, core::ContractCallback::make(std::move(done)));
    ASSERT_TRUE(fixture.frameUntil([&first] { return !first.prepared.empty(); }));
    fixture.frames(3);
    EXPECT_EQ(failure, HttpClient::Failure::None);
    EXPECT_EQ(changeWithKeys(), HAYLEN_RESULT_OK);

    getHttp().cancel(request);
    ASSERT_TRUE(fixture.frameUntil([&first] { return first.completedFailure != HttpClient::Failure::None; }));
    EXPECT_EQ(failure, HttpClient::Failure::Cancelled);
    EXPECT_EQ(first.completedFailure, HttpClient::Failure::Cancelled);
    EXPECT_EQ(releaseKeys(), HAYLEN_RESULT_STALE);
    EXPECT_TRUE(server.getExchanges().empty());
}

// An interceptor of C++ holds a request with an object, which changes it, answers it and releases it as it goes, and the end of the owner of a hold releases it too. No request is held outside the `prepare` of an interceptor or without a time and a reason.
TEST_F(HttpServiceTest, AnInterceptorOfCppHoldsARequestWithAnObject) {
    class Holder final : public Http::Interceptor {
      public:
        Holder(Http& client, core::Lifetime lifetime) : http(client), owner(std::move(lifetime)) {}

        [[nodiscard]] std::optional<Http::Response> prepare(std::uint64_t number, Http::Request&) override {
            EXPECT_THROW(static_cast<void>(http.hold(number, {.seconds = 10.0})), std::invalid_argument);
            EXPECT_THROW(static_cast<void>(http.hold(number, {.seconds = 0.0, .reason = "the test"})), std::invalid_argument);
            hold = http.hold(number, {.owner = owner, .seconds = 10.0, .reason = "the test"});
            return std::nullopt;
        }
        void complete(const Http::Request&, const Http::Result&) override {}

        Http& http;
        core::Lifetime owner;
        Http::Hold hold;
    };

    Http& http = fixture.engine().getService<NetPlugin>().getHttp();
    EXPECT_THROW(static_cast<void>(http.hold(1, {.seconds = 10.0, .reason = "the test"})), std::logic_error);

    core::LifetimeSource source;
    core::LifetimeSource owner;
    const auto holder = std::make_shared<Holder>(http, owner.getLifetime());
    http.addInterceptor(holder, source.getLifetime());
    std::optional<Http::Result> result;
    // clang-format off
    const auto start = [&] {
        result.reset();
        static_cast<void>(http.send({.url = url()}, [&result](Http::Result answer) { result.emplace(std::move(answer)); }, {}));
        ASSERT_TRUE(fixture.frameUntil([&holder] { return holder->hold.findRequest() != nullptr; }));
        EXPECT_FALSE(result);
    };
    // clang-format on

    start();
    holder->hold.findRequest()->headers.emplace_back("Range", "bytes=0-1");
    holder->hold = {};
    ASSERT_TRUE(fixture.frameUntil([&result] { return result.has_value(); }));
    ASSERT_TRUE(result->isOk());
    EXPECT_EQ(result->getValue().body, "01");

    start();
    holder->hold.answer({.head = {.status = 401}, .body = "No key."});
    holder->hold.release();
    EXPECT_EQ(holder->hold.findRequest(), nullptr);
    ASSERT_TRUE(fixture.frameUntil([&result] { return result.has_value(); }));
    ASSERT_TRUE(result->isOk());
    EXPECT_EQ(result->getValue().head.status, 401);

    start();
    owner.end();
    ASSERT_TRUE(fixture.frameUntil([&result] { return result.has_value(); }));
    ASSERT_TRUE(result->isOk());
    EXPECT_EQ(result->getValue().body.size(), 20U);
}

// A request changes only while an interceptor prepares it, and the service refuses an address that is no HTTP address.
TEST_F(HttpServiceTest, RefusesAChangeOutsideThePrepareOfAnInterceptorAndAnAddressOfAnotherScheme) {
    try {
        getHttp().setHeader(1, "Range", "bytes=0-9");
        ADD_FAILURE() << "The change passed.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_STALE);
    }

    std::function<void(const HttpClient::Answer&)> done = [](const HttpClient::Answer&) { ADD_FAILURE() << "The refused request answered."; };
    try {
        static_cast<void>(getHttp().send({.method = "GET", .url = "ftp://example.com/file", .headers = core::Variant(), .body = {}, .timeout = 10.0F, .maxResponseBytes = 1024, .next = nullptr}, {}, core::ContractCallback::make(std::move(done))));
        ADD_FAILURE() << "The request passed.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_INVALID);
        EXPECT_STREQ(error.what(), R"(The address "ftp://example.com/file" of an HTTP request needs to start with "http://" or "https://".)");
    }
}

} // namespace haylen::net
