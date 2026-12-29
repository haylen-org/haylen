#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/net/WebTransport.hpp"
#include "haylen/net/WebTransportLink.hpp"
#include "haylen/net/WebTransportStream.hpp"
#include "haylen/platform/WebTransportsClient.hpp"
#include "haylen/test/FakePlatformWebTransportConnection.hpp"
#include "haylen/test/FakePlatformWebTransports.hpp"
#include "support/ContractFailure.hpp"

namespace haylen::net {

// A session over the fakes of the platform, whose connection the test drives with the events of a server.
class WebTransportTest : public ::testing::Test {
  protected:
    using EventKind = platform::WebTransportsClient::EventKind;

    void SetUp() override {
        // clang-format off
        service.answers.open = [this](const platform::WebTransportsClient::Request& request, HaylenCallback events) {
            url = request.url;
            headers.clear();
            for (const HaylenPlatformWebTransportsHeader& header : request.headers) {
                const platform::WebTransportsClient::Header read = platform::WebTransportsClient::Header::fromC(header);
                headers.push_back(std::string(read.name) + ": " + std::string(read.value));
            }

            listener.emplace(events);
            return connection.getClient();
        };
        connection.answers.openStream = [this](const platform::WebTransportConnectionClient::StreamOptions& options) {
            directions.push_back(options.bidirectional);
            return static_cast<std::int64_t>(directions.size() * 4);
        };
        connection.answers.write = [this](std::int64_t stream, std::span<const std::byte> data) {
            actions.push_back(std::to_string(stream) + " " + toText(data));
        };
        connection.answers.finishStream = [this](std::int64_t stream) {
            actions.push_back(std::to_string(stream) + " finished");
        };
        connection.answers.resetStream = [this](std::int64_t stream, std::uint32_t code) {
            actions.push_back(std::to_string(stream) + " reset " + std::to_string(code));
        };
        connection.answers.sendDatagram = [this](std::span<const std::byte> data) {
            actions.push_back("datagram " + toText(data));
        };
        connection.answers.getBufferedAmount = [] {
            return std::uint64_t{42};
        };
        connection.answers.close = [this](std::uint32_t code, std::string_view reason) {
            actions.push_back("closed " + std::to_string(code) + " " + std::string(reason));
        };
        connection.answers.release = [this] {
            actions.emplace_back("released");
            listener.reset();
        };
        // clang-format on
    }

    [[nodiscard]] static std::string toText(std::span<const std::byte> data) {
        return {reinterpret_cast<const char*>(data.data()), data.size()};
    }

    [[nodiscard]] static std::span<const std::byte> toBytes(std::string_view text) {
        return std::as_bytes(std::span(text));
    }

    void report(const platform::WebTransportsClient::Event& event) const {
        const HaylenPlatformWebTransportsEvent item = platform::WebTransportsClient::Event::toC(event);
        listener->invoke(item.header);
    }

    // A session that opened, with datagrams of at most 100 bytes.
    [[nodiscard]] std::shared_ptr<WebTransport> open() {
        std::shared_ptr<WebTransport> transport = WebTransport::connect(service.getClient(), "https://play.example.com/match", {});
        report({.kind = EventKind::Opened, .maxDatagramSize = 100});
        EXPECT_TRUE(transport->pump());
        EXPECT_EQ(transport->getState(), WebTransport::State::Open);
        return transport;
    }

    // Writes what a stream tells into the actions, after its name.
    void listen(WebTransportStream& stream, const std::string& name) {
        // clang-format off
        std::ignore = stream.received.connect([this, name](std::span<const std::byte> data) {
            actions.push_back(name + " received " + toText(data));
        });
        std::ignore = stream.finished.connect([this, name] {
            actions.push_back(name + " finished");
        });
        std::ignore = stream.aborted.connect([this, name](std::uint32_t code) {
            actions.push_back(name + " reset " + std::to_string(code));
        });
        std::ignore = stream.stopped.connect([this, name](std::uint32_t code) {
            actions.push_back(name + " stopped " + std::to_string(code));
        });
        // clang-format on
    }

    test::FakePlatformWebTransportConnection connection;
    test::FakePlatformWebTransports service;
    std::optional<core::ContractCallback> listener;
    std::string url;
    std::vector<std::string> headers;
    std::vector<bool> directions;
    std::vector<std::string> actions;
};

TEST_F(WebTransportTest, HandsThePlatformTheAddressAndTheHeaders) {
    const std::shared_ptr<WebTransport> transport = WebTransport::connect(service.getClient(), "https://play.example.com/match", {.headers = {{.name = "Authorization", .value = "Bearer token"}}});
    EXPECT_EQ(url, "https://play.example.com/match");
    EXPECT_EQ(headers, std::vector<std::string>{"authorization: Bearer token"});
    EXPECT_EQ(transport->getState(), WebTransport::State::Connecting);
    EXPECT_EQ(test::ContractFailure::codeOf([&] { static_cast<void>(transport->openStream({})); }), "notOpen");
    EXPECT_EQ(test::ContractFailure::codeOf([&] { transport->sendDatagram({}); }), "notOpen");
}

TEST_F(WebTransportTest, RefusesAnAddressAHashAndAHeaderThatNoSessionTakes) {
    const std::vector<WebTransport::Header> refused{{.name = "", .value = "a"}, {.name = "two words", .value = "a"}, {.name = "Connection", .value = "close"}, {.name = "x-room", .value = "7\r\nx-admin: 1"}};
    for (const WebTransport::Header& header : refused) {
        EXPECT_THROW(static_cast<void>(WebTransport::connect(service.getClient(), "https://play.example.com", {.headers = {header}})), std::invalid_argument) << header.name;
    }

    EXPECT_THROW(static_cast<void>(WebTransport::connect(service.getClient(), "wss://play.example.com", {})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(WebTransport::connect(service.getClient(), "https://play.example.com", {.serverCertificateHashes = {"ab"}})), std::invalid_argument);
    EXPECT_TRUE(service.calls.empty());
}

TEST_F(WebTransportTest, IsUnsupportedWhereThePlatformHasNoWebTransport) {
    try {
        static_cast<void>(WebTransport::connect(platform::WebTransportsClient(), "https://play.example.com", {}));
        FAIL() << "A session without the service of the platform was made.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_UNSUPPORTED);
    }
}

TEST_F(WebTransportTest, WritesOnTheStreamsThatItOpens) {
    const std::shared_ptr<WebTransport> transport = open();
    const std::shared_ptr<WebTransportStream> both = transport->openStream({});
    const std::shared_ptr<WebTransportStream> outgoing = transport->openStream({.bidirectional = false});
    EXPECT_EQ(directions, (std::vector<bool>{true, false}));
    EXPECT_TRUE(both->isReadable() && both->isWritable());
    EXPECT_FALSE(outgoing->isReadable());

    both->write(toBytes("hello"));
    outgoing->write(toBytes("state"));
    outgoing->finish();
    both->finish();
    EXPECT_EQ(actions, (std::vector<std::string>{"4 hello", "8 state", "8 finished", "4 finished"}));
    EXPECT_EQ(test::ContractFailure::codeOf([&] { both->write(toBytes("late")); }), "notOpen");
    EXPECT_TRUE(both->isReadable());
    EXPECT_FALSE(both->isWritable());
}

TEST_F(WebTransportTest, HearsTheStreamsOfTheServerFromTheirFirstByte) {
    const std::shared_ptr<WebTransport> transport = open();
    std::vector<std::shared_ptr<WebTransportStream>> remote;
    // clang-format off
    std::ignore = transport->streamOpened.connect([&](const std::shared_ptr<WebTransportStream>& stream) {
        listen(*stream, std::to_string(stream->getId()));
        remote.push_back(stream);
    });
    // clang-format on

    report({.kind = EventKind::StreamOpened, .stream = 3});
    report({.kind = EventKind::Received, .stream = 3, .data = toBytes("news")});
    report({.kind = EventKind::Finished, .stream = 3});
    report({.kind = EventKind::StreamOpened, .stream = 1, .bidirectional = true});
    report({.kind = EventKind::Received, .stream = 1, .data = toBytes("ask")});
    EXPECT_TRUE(actions.empty());
    EXPECT_TRUE(transport->pump());
    EXPECT_EQ(actions, (std::vector<std::string>{"3 received news", "3 finished", "1 received ask"}));

    ASSERT_EQ(remote.size(), 2U);
    EXPECT_FALSE(remote[0]->isWritable());
    EXPECT_THROW(remote[0]->write(toBytes("answer")), std::logic_error);
    remote[1]->write(toBytes("answer"));
    EXPECT_EQ(actions.back(), "1 answer");
}

TEST_F(WebTransportTest, TellsTheCodesOfAServerThatGivesAStreamUp) {
    const std::shared_ptr<WebTransport> transport = open();
    const std::shared_ptr<WebTransportStream> stream = transport->openStream({});
    listen(*stream, "stream");

    report({.kind = EventKind::Stopped, .stream = 4, .closeCode = 7});
    EXPECT_TRUE(transport->pump());
    EXPECT_FALSE(stream->isWritable());
    EXPECT_NO_THROW(stream->write(toBytes("dropped")));

    report({.kind = EventKind::Reset, .stream = 4, .closeCode = 9});
    EXPECT_TRUE(transport->pump());
    EXPECT_FALSE(stream->isReadable());
    EXPECT_EQ(actions, (std::vector<std::string>{"stream stopped 7", "stream reset 9"}));
}

TEST_F(WebTransportTest, ReportsNothingMoreOfAStreamThatItGaveUp) {
    const std::shared_ptr<WebTransport> transport = open();
    const std::shared_ptr<WebTransportStream> stream = transport->openStream({});
    listen(*stream, "stream");

    report({.kind = EventKind::Received, .stream = 4, .data = toBytes("late")});
    stream->reset(5);
    stream->reset(6);
    EXPECT_TRUE(transport->pump());
    EXPECT_EQ(actions, std::vector<std::string>{"4 reset 5"});
    EXPECT_EQ(test::ContractFailure::codeOf([&] { stream->write(toBytes("more")); }), "notOpen");
}

TEST_F(WebTransportTest, SendsAndReceivesDatagramsAndMeasuresTheSession) {
    const std::shared_ptr<WebTransport> transport = open();
    // clang-format off
    std::ignore = transport->datagramReceived.connect([this](std::span<const std::byte> data) {
        actions.push_back("received " + toText(data));
    });
    // clang-format on
    transport->sendDatagram(toBytes("ping"));
    EXPECT_FALSE(transport->getRoundTrip().has_value());
    report({.kind = EventKind::Datagram, .data = toBytes("pong")});
    report({.kind = EventKind::Measured, .roundTrip = 0.025});
    EXPECT_TRUE(transport->pump());
    EXPECT_EQ(actions, (std::vector<std::string>{"datagram ping", "received pong"}));
    EXPECT_DOUBLE_EQ(transport->getRoundTrip().value_or(0.0), 0.025);
    EXPECT_EQ(transport->getBufferedAmount(), 42U);
    EXPECT_EQ(transport->getMaxDatagramSize(), 100U);
    EXPECT_EQ(test::ContractFailure::codeOf([&] { transport->sendDatagram(std::vector<std::byte>(101)); }), "tooLarge");
}

TEST_F(WebTransportTest, ClosesWithItsCodeAndReportsTheEndAlone) {
    const std::shared_ptr<WebTransport> transport = open();
    // clang-format off
    std::ignore = transport->datagramReceived.connect([this](std::span<const std::byte>) {
        actions.emplace_back("received");
    });
    std::ignore = transport->closed.connect([this](std::uint32_t code, std::string_view reason) {
        actions.push_back("heard " + std::to_string(code) + " " + std::string(reason));
    });
    // clang-format on
    const std::shared_ptr<WebTransportStream> stream = transport->openStream({});
    report({.kind = EventKind::Datagram, .data = toBytes("late")});
    transport->close(3, "The match ended.");
    EXPECT_EQ(transport->getState(), WebTransport::State::Closing);
    EXPECT_EQ(test::ContractFailure::codeOf([&] { stream->write(toBytes("late")); }), "notOpen");
    EXPECT_TRUE(transport->pump());
    EXPECT_EQ(actions, (std::vector<std::string>{"closed 3 The match ended.", "released", "heard 3 The match ended."}));
    EXPECT_EQ(transport->getState(), WebTransport::State::Closed);
    EXPECT_FALSE(transport->pump());

    EXPECT_EQ(test::ContractFailure::codeOf([&] { open()->close(0, std::string(WebTransport::kMaxReasonSize + 1, 'a')); }), "tooLarge");
}

TEST_F(WebTransportTest, TellsTheFailureAndThenTheEndOfASession) {
    const std::shared_ptr<WebTransport> transport = WebTransport::connect(service.getClient(), "https://play.example.com/match", {});
    // clang-format off
    std::ignore = transport->failed.connect([this](const Failure& reason) {
        actions.push_back("failed " + std::string(core::EnumNames<Failure::Code>::name(reason.code)) + " " + std::string(reason.message));
    });
    std::ignore = transport->closed.connect([this](std::uint32_t code, std::string_view) {
        actions.push_back("heard " + std::to_string(code));
    });
    // clang-format on
    report({.kind = EventKind::Failed, .code = "failed", .message = "The server refused the session."});
    report({.kind = EventKind::Closed});
    EXPECT_TRUE(transport->pump());
    EXPECT_EQ(actions, (std::vector<std::string>{"failed failed The server refused the session.", "released", "heard 0"}));
}

TEST_F(WebTransportTest, ClosesWithTheOwnerThatItsLinkTiesItTo) {
    const std::shared_ptr<WebTransport> transport = open();
    WebTransportLink link(transport);
    EXPECT_TRUE(link.isConnected());
    link.disconnect();
    EXPECT_FALSE(link.isConnected());
    EXPECT_EQ(transport->getState(), WebTransport::State::Closing);
}

} // namespace haylen::net
