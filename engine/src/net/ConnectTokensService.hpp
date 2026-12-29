#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include "haylen/net/ConnectToken.hpp"
#include "haylen/net/ConnectTokensClient.hpp"
#include "haylen/net/ConnectTokensProvider.hpp"
#include "haylen/net/KeyPair.hpp"

namespace haylen::net {

// The service `haylen.net.ConnectTokens`, through which plugins of every language make and read the connect tokens of UDP sessions. It keeps what its last call answered until the next one.
class ConnectTokensService final : public ConnectTokensProvider {
  public:
    [[nodiscard]] KeyPair makeKeyPair() override;
    [[nodiscard]] std::span<const std::byte> sign(std::span<const std::byte> secretKey, const ConnectTokensClient::TokenOptions& options) override;
    [[nodiscard]] ConnectTokensClient::Claims verify(std::span<const std::byte> token, std::span<const std::byte> publicKey) override;

  private:
    ConnectToken::KeyPair keys;
    std::vector<std::byte> signedToken;
    std::optional<ConnectToken::Claims> claims;
};

} // namespace haylen::net
