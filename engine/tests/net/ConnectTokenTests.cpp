#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/net/ConnectToken.hpp"

namespace haylen::net {

class ConnectTokenTest : public ::testing::Test {
  protected:
    [[nodiscard]] static std::vector<std::byte> bytesOf(const std::string& text) {
        const std::span<const std::byte> bytes = std::as_bytes(std::span(text));
        return {bytes.begin(), bytes.end()};
    }

    ConnectToken::KeyPair keys = ConnectToken::makeKeyPair();
};

TEST_F(ConnectTokenTest, ReadsTheClaimsOfATokenThatItsKeySigned) {
    const std::vector<std::byte> token = ConnectToken::sign(keys.secretKey, {.server = "eu-1", .expiresAt = 1700000000, .data = bytesOf("account 7")});
    const std::optional<ConnectToken::Claims> claims = ConnectToken::verify(token, keys.publicKey);
    ASSERT_TRUE(claims.has_value());
    EXPECT_EQ(claims->server, "eu-1");
    EXPECT_EQ(claims->expiresAt, 1700000000);
    EXPECT_EQ(claims->data, bytesOf("account 7"));

    const std::vector<std::byte> other = ConnectToken::sign(keys.secretKey, {.server = "eu-1", .expiresAt = 1700000000, .data = bytesOf("account 7")});
    const std::optional<ConnectToken::Claims> otherClaims = ConnectToken::verify(other, keys.publicKey);
    ASSERT_TRUE(otherClaims.has_value());
    EXPECT_NE(claims->nonce, otherClaims->nonce);
}

// A token that another key signed, whose bytes someone changed, that someone cut short or that carries more bytes after its signature is refused.
TEST_F(ConnectTokenTest, RefusesATokenThatItsKeyDidNotSign) {
    const std::vector<std::byte> token = ConnectToken::sign(keys.secretKey, {.server = "eu-1", .expiresAt = 1700000000, .data = bytesOf("account 7")});
    EXPECT_FALSE(ConnectToken::verify(token, ConnectToken::makeKeyPair().publicKey).has_value());

    for (std::size_t index = 0; index < token.size(); ++index) {
        std::vector<std::byte> changed = token;
        changed[index] ^= std::byte{1};
        EXPECT_FALSE(ConnectToken::verify(changed, keys.publicKey).has_value()) << index;
    }

    for (std::size_t size = 0; size < token.size(); ++size) {
        EXPECT_FALSE(ConnectToken::verify(std::span(token).first(size), keys.publicKey).has_value()) << size;
    }

    std::vector<std::byte> longer = token;
    longer.push_back(std::byte{0});
    EXPECT_FALSE(ConnectToken::verify(longer, keys.publicKey).has_value());
}

TEST_F(ConnectTokenTest, RefusesClaimsOutOfTheirRanges) {
    EXPECT_THROW(static_cast<void>(ConnectToken::sign(keys.secretKey, {.server = "", .expiresAt = 0, .data = {}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(ConnectToken::sign(keys.secretKey, {.server = std::string(ConnectToken::kMaxServerSize + 1, 's'), .expiresAt = 0, .data = {}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(ConnectToken::sign(keys.secretKey, {.server = "eu-1", .expiresAt = 0, .data = std::vector<std::byte>(ConnectToken::kMaxDataSize + 1)})), std::invalid_argument);

    const std::vector<std::byte> largest = ConnectToken::sign(keys.secretKey, {.server = std::string(ConnectToken::kMaxServerSize, 's'), .expiresAt = 0, .data = std::vector<std::byte>(ConnectToken::kMaxDataSize)});
    EXPECT_EQ(largest.size(), ConnectToken::kMaxSize);
    EXPECT_TRUE(ConnectToken::verify(largest, keys.publicKey).has_value());
}

} // namespace haylen::net
