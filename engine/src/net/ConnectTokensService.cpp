#include "net/ConnectTokensService.hpp"

#include "haylen/net/Failure.hpp"
#include "net/ContractArguments.hpp"

namespace haylen::net {

KeyPair ConnectTokensService::makeKeyPair() {
    keys = ConnectToken::makeKeyPair();
    return {.secretKey = std::as_bytes(std::span(keys.secretKey)), .publicKey = std::as_bytes(std::span(keys.publicKey))};
}

std::span<const std::byte> ConnectTokensService::sign(std::span<const std::byte> secretKey, const ConnectTokensClient::TokenOptions& options) {
    const ConnectToken::Key key = ContractArguments::readKey(secretKey, "secretKey");
    signedToken = ContractArguments::checked([&] { return ConnectToken::sign(key, {.server = options.server, .expiresAt = ConnectToken::getExpiry(options.expiresIn), .data = options.data}); });
    return signedToken;
}

ConnectTokensClient::Claims ConnectTokensService::verify(std::span<const std::byte> token, std::span<const std::byte> publicKey) {
    claims = ConnectToken::verify(token, ContractArguments::readKey(publicKey, "publicKey"));
    if (!claims) {
        throw Failure::makeError(Failure::Code::TokenInvalid, "The bytes are no connect token that the key \"publicKey\" verifies. Check the token and the public key of the backend that signed it.");
    }

    return {.server = claims->server, .expiresAt = claims->expiresAt, .data = claims->data};
}

} // namespace haylen::net
