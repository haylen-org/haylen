#include <gtest/gtest.h>

#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "net/WebSocketProtocol.hpp"

namespace haylen::net {

// The protocol of the client reads what a server sends as hostile bytes, so every frame and answer is checked before the connection trusts it.
class WebSocketProtocolTest : public ::testing::Test {
  protected:
    // The key and the accept key of the example of RFC 6455.
    static constexpr std::string_view kKey = "dGhlIHNhbXBsZSBub25jZQ==";
    static constexpr std::string_view kAccept = "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=";

    static std::string makeAnswer(std::string_view extraHeaders) {
        std::string answer = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: ";
        answer += kAccept;
        answer += "\r\n";
        answer += extraHeaders;
        answer += "\r\n";
        return answer;
    }

    // Writes a frame of the server, which carries no mask.
    static std::string makeServerFrame(unsigned first, std::string_view payload) {
        std::string frame{static_cast<char>(first)};
        const std::size_t size = payload.size();
        if (size < 126) {
            frame.push_back(static_cast<char>(size));
        } else {
            frame.push_back(static_cast<char>(127));
            for (int shift = 56; shift >= 0; shift -= 8) {
                frame.push_back(static_cast<char>((size >> static_cast<unsigned>(shift)) & 0xFFU));
            }
        }

        frame += payload;
        return frame;
    }

    static void expectInvalidAddress(std::string_view url, std::string_view message) {
        try {
            std::ignore = WebSocketProtocol::parseAddress(url);
            ADD_FAILURE() << "The address " << url << " was accepted.";
        } catch (const std::invalid_argument& error) {
            EXPECT_EQ(error.what(), message);
        }
    }
};

TEST_F(WebSocketProtocolTest, ReadsTheHostPortAndTargetOfAnAddress) {
    const WebSocketProtocol::Address plain = WebSocketProtocol::parseAddress("ws://example.com?room=1");
    EXPECT_EQ(plain.host, "example.com");
    EXPECT_EQ(plain.port, 80);
    EXPECT_EQ(plain.target, "/?room=1");
    EXPECT_FALSE(plain.secure);

    const WebSocketProtocol::Address secure = WebSocketProtocol::parseAddress("wss://[::1]:8443/chat");
    EXPECT_EQ(secure.host, "::1");
    EXPECT_EQ(secure.port, 8443);
    EXPECT_EQ(secure.target, "/chat");
    EXPECT_TRUE(secure.secure);
}

TEST_F(WebSocketProtocolTest, RefusesAddressesThatAWebSocketCannotOpen) {
    expectInvalidAddress("http://example.com", "The WebSocket address \"http://example.com\" must start with \"ws://\" or \"wss://\".");
    expectInvalidAddress("ws://example.com/#top", "The WebSocket address \"ws://example.com/#top\" has a fragment, which a WebSocket cannot carry.");
    expectInvalidAddress("ws://example.com/chat?name=a\r\nHost: b", "The WebSocket address holds a space, a line break or another control character. Write it percent-encoded, such as \"%20\" for a space.");
    expectInvalidAddress("ws://user@example.com", "The WebSocket address \"ws://user@example.com\" names a user, which a WebSocket cannot carry.");
    expectInvalidAddress("ws://[::1/", "The WebSocket address \"ws://[::1/\" opens a bracket around its host and never closes it.");
    expectInvalidAddress("ws://:80/", "The WebSocket address \"ws://:80/\" names no host.");
    expectInvalidAddress("ws://example.com:99999", "The WebSocket address \"ws://example.com:99999\" has the port \"99999\", and a port is a number from 1 to 65535.");
}

TEST_F(WebSocketProtocolTest, AcceptsAnUpgradeWithTheAcceptKeyOfTheRequest) {
    EXPECT_EQ(WebSocketProtocol::getAccept(kKey), kAccept);

    const WebSocketProtocol::Upgrade upgrade = WebSocketProtocol::readUpgrade(makeAnswer("Sec-WebSocket-Protocol: chat\r\n"), kKey, {"chat", "json"});
    EXPECT_EQ(upgrade.failure, "");
    EXPECT_EQ(upgrade.protocol, "chat");
}

TEST_F(WebSocketProtocolTest, RefusesAnUpgradeThatTheRequestDidNotAskFor) {
    EXPECT_EQ(WebSocketProtocol::readUpgrade(makeAnswer(""), "c29tZSBvdGhlciBrZXk=", {}).failure, "The server answered the key of the upgrade request with a wrong accept key.");
    EXPECT_EQ(WebSocketProtocol::readUpgrade(makeAnswer("Sec-WebSocket-Extensions: permessage-deflate\r\n"), kKey, {}).failure, "The server turned on an extension of WebSocket that the request did not offer.");
    EXPECT_EQ(WebSocketProtocol::readUpgrade(makeAnswer("Sec-WebSocket-Protocol: xml\r\n"), kKey, {"chat"}).failure, "The server chose the subprotocol \"xml\", which the request did not offer.");
    EXPECT_EQ(WebSocketProtocol::readUpgrade("HTTP/1.1 101 Switching Protocols\r\nUpgrade: h2c\r\nConnection: Upgrade\r\n\r\n", kKey, {}).failure, "The server switched to another protocol than WebSocket.");
    EXPECT_EQ(WebSocketProtocol::readUpgrade("SSH-2.0-server\r\n\r\n", kKey, {}).failure, "The server did not answer the upgrade request with HTTP.");
}

TEST_F(WebSocketProtocolTest, MasksTheFramesOfTheClient) {
    for (const std::string_view message : {"", "Hello", "Eight by", "A message of more than two blocks"}) {
        const std::string frame = WebSocketProtocol::makeFrame(WebSocketProtocol::Opcode::Text, message);
        ASSERT_EQ(frame.size(), 2U + 4U + message.size());
        EXPECT_EQ(static_cast<unsigned char>(frame[0]), 0x81U);
        EXPECT_EQ(static_cast<unsigned char>(frame[1]), 0x80U | message.size());

        std::string payload;
        for (std::size_t index = 0; index < message.size(); ++index) {
            payload.push_back(static_cast<char>(frame[6 + index] ^ frame[2 + (index % 4)]));
        }

        EXPECT_EQ(payload, message);
    }
}

TEST_F(WebSocketProtocolTest, WaitsForTheWholeFrameBeforeItReadsIt) {
    const std::string payload(70000, 'x');
    const std::string frame = makeServerFrame(0x82U, payload);
    for (const std::size_t size : {std::size_t{1}, std::size_t{5}, frame.size() - 1}) {
        const WebSocketProtocol::Read partial = WebSocketProtocol::readFrame(std::string_view(frame).substr(0, size), payload.size());
        EXPECT_FALSE(partial.frame.has_value());
        EXPECT_EQ(partial.failureCode, 0);
    }

    const WebSocketProtocol::Read read = WebSocketProtocol::readFrame(frame + "next", payload.size());
    ASSERT_TRUE(read.frame.has_value());
    EXPECT_EQ(read.consumed, frame.size());
    EXPECT_EQ(read.frame->opcode, WebSocketProtocol::Opcode::Binary);
    EXPECT_EQ(read.frame->payload.size(), payload.size());
}

TEST_F(WebSocketProtocolTest, RefusesFramesThatBreakTheProtocol) {
    const WebSocketProtocol::Read masked = WebSocketProtocol::readFrame(std::string{static_cast<char>(0x81), static_cast<char>(0x80)}, 16);
    EXPECT_EQ(masked.failureCode, WebSocketProtocol::kProtocolError);
    EXPECT_EQ(masked.failure, "The server sent a masked frame, and only a client masks its frames.");

    const WebSocketProtocol::Read reserved = WebSocketProtocol::readFrame(makeServerFrame(0xC1U, "a"), 16);
    EXPECT_EQ(reserved.failureCode, WebSocketProtocol::kProtocolError);

    const WebSocketProtocol::Read unknown = WebSocketProtocol::readFrame(makeServerFrame(0x83U, "a"), 16);
    EXPECT_EQ(unknown.failure, "The server sent a frame of the unknown kind 3.");

    const WebSocketProtocol::Read splitPing = WebSocketProtocol::readFrame(makeServerFrame(0x09U, "a"), 16);
    EXPECT_EQ(splitPing.failure, "The server sent a control frame that is split or longer than 125 bytes.");

    const WebSocketProtocol::Read tooBig = WebSocketProtocol::readFrame(makeServerFrame(0x81U, "12345"), 4);
    EXPECT_EQ(tooBig.failureCode, WebSocketProtocol::kMessageTooBig);
    EXPECT_EQ(tooBig.failure, "The server sent a WebSocket message larger than the maximum of 4 bytes.");
}

} // namespace haylen::net
