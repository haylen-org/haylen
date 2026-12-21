#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <optional>

#include "net/UdpHandshake.hpp"

namespace haylen::net {

class UdpHandshakeTest : public ::testing::Test {
  protected:
    struct Pair {
        UdpHandshake::Key secretKey{};
        UdpHandshake::Key publicKey{};
    };

    [[nodiscard]] static Pair makePair() {
        Pair pair;
        pair.secretKey = UdpHandshake::makeRandomKey();
        pair.publicKey = UdpHandshake::getPublicKey(pair.secretKey);
        return pair;
    }
};

// A client and a server that agree their secrets from their own keys derive the same keys, and a client that agreed with another static key derives others.
TEST_F(UdpHandshakeTest, AgreesTheSameKeysOnBothSides) {
    const Pair client = makePair();
    const Pair server = makePair();
    const Pair serverStatic = makePair();
    const Pair otherStatic = makePair();

    const std::optional<UdpHandshake::Key> clientShared = UdpHandshake::exchange(client.secretKey, server.publicKey);
    const std::optional<UdpHandshake::Key> serverShared = UdpHandshake::exchange(server.secretKey, client.publicKey);
    ASSERT_TRUE(clientShared.has_value() && serverShared.has_value());
    EXPECT_EQ(*clientShared, *serverShared);

    const std::optional<UdpHandshake::Key> clientStatic = UdpHandshake::exchange(client.secretKey, serverStatic.publicKey);
    const std::optional<UdpHandshake::Key> serverSide = UdpHandshake::exchange(serverStatic.secretKey, client.publicKey);
    const std::optional<UdpHandshake::Key> wrongStatic = UdpHandshake::exchange(client.secretKey, otherStatic.publicKey);
    ASSERT_TRUE(clientStatic.has_value() && serverSide.has_value() && wrongStatic.has_value());

    const UdpHandshake::Keys clientKeys = UdpHandshake::deriveKeys(*clientShared, clientStatic, client.publicKey, server.publicKey);
    const UdpHandshake::Keys serverKeys = UdpHandshake::deriveKeys(*serverShared, serverSide, client.publicKey, server.publicKey);
    const UdpHandshake::Keys wrongKeys = UdpHandshake::deriveKeys(*clientShared, wrongStatic, client.publicKey, server.publicKey);
    const UdpHandshake::Keys plainKeys = UdpHandshake::deriveKeys(*clientShared, std::nullopt, client.publicKey, server.publicKey);
    EXPECT_EQ(clientKeys.client, serverKeys.client);
    EXPECT_EQ(clientKeys.server, serverKeys.server);
    EXPECT_EQ(clientKeys.resume, serverKeys.resume);
    EXPECT_NE(clientKeys.client, clientKeys.server);
    EXPECT_NE(clientKeys.client, wrongKeys.client);
    EXPECT_NE(clientKeys.client, plainKeys.client);
}

// A public key of a small order, such as all zeros, agrees a secret of zeros with any key, so it agrees nothing.
TEST_F(UdpHandshakeTest, RefusesAPublicKeyOfASmallOrder) {
    EXPECT_FALSE(UdpHandshake::exchange(makePair().secretKey, UdpHandshake::Key{}).has_value());
}

// A cookie holds for its address, its ephemeral key and its window of time alone.
TEST_F(UdpHandshakeTest, BindsACookieToItsAddressKeyAndWindow) {
    const UdpHandshake::Key secret = UdpHandshake::makeRandomKey();
    const UdpHandshake::Key ephemeral = makePair().publicKey;
    const UdpProtocol::Cookie cookie = UdpHandshake::makeCookie(secret, 4, "10.0.0.2", 5000, ephemeral);
    EXPECT_TRUE(UdpHandshake::isEqual(cookie, UdpHandshake::makeCookie(secret, 4, "10.0.0.2", 5000, ephemeral)));
    EXPECT_FALSE(UdpHandshake::isEqual(cookie, UdpHandshake::makeCookie(secret, 5, "10.0.0.2", 5000, ephemeral)));
    EXPECT_FALSE(UdpHandshake::isEqual(cookie, UdpHandshake::makeCookie(secret, 4, "10.0.0.3", 5000, ephemeral)));
    EXPECT_FALSE(UdpHandshake::isEqual(cookie, UdpHandshake::makeCookie(secret, 4, "10.0.0.2", 5001, ephemeral)));
    EXPECT_FALSE(UdpHandshake::isEqual(cookie, UdpHandshake::makeCookie(secret, 4, "10.0.0.2", 5000, makePair().publicKey)));
    EXPECT_FALSE(UdpHandshake::isEqual(cookie, UdpHandshake::makeCookie(UdpHandshake::makeRandomKey(), 4, "10.0.0.2", 5000, ephemeral)));
}

// A welcome opens only under its key and with the header it was sealed with, so an accept whose keys or header someone changed opens never.
TEST_F(UdpHandshakeTest, OpensAWelcomeOnlyUnderItsKeyAndHeader) {
    const UdpHandshake::Key key = UdpHandshake::makeRandomKey();
    std::array<std::byte, 65> header{};
    header[0] = std::byte{3};
    std::array<std::byte, UdpProtocol::kWelcomeSize> welcome{};
    welcome[0] = std::byte{42};
    std::array<std::byte, UdpProtocol::kWelcomeSize + UdpProtocol::kTagSize> sealed{};
    UdpHandshake::sealWelcome(key, header, welcome, sealed);

    std::array<std::byte, UdpProtocol::kWelcomeSize> opened{};
    ASSERT_TRUE(UdpHandshake::openWelcome(key, header, sealed, opened));
    EXPECT_EQ(opened, welcome);

    EXPECT_FALSE(UdpHandshake::openWelcome(UdpHandshake::makeRandomKey(), header, sealed, opened));
    std::array<std::byte, 65> otherHeader = header;
    otherHeader[64] = std::byte{1};
    EXPECT_FALSE(UdpHandshake::openWelcome(key, otherHeader, sealed, opened));
    sealed[3] ^= std::byte{1};
    EXPECT_FALSE(UdpHandshake::openWelcome(key, header, sealed, opened));
}

} // namespace haylen::net
