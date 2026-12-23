#include "content/crypto/KeyExchange.hpp"

#include <monocypher.h>

#include "haylen/content/SecureMemory.hpp"

namespace haylen::content {

KeyExchange::Key KeyExchange::getPublicKey(const Key& secretKey) noexcept {
    Key publicKey{};
    crypto_x25519_public_key(publicKey.data(), secretKey.data());
    return publicKey;
}

std::optional<KeyExchange::Key> KeyExchange::agree(const Key& secretKey, const Key& publicKey) noexcept {
    Key shared{};
    crypto_x25519(shared.data(), secretKey.data(), publicKey.data());
    if (SecureMemory::isEqual(shared, Key{})) {
        return std::nullopt;
    }

    return shared;
}

} // namespace haylen::content
