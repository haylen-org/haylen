#include "net/UdpHandshake.hpp"

#include <monocypher.h>

#include <algorithm>
#include <string>

#include "content/crypto/Aead.hpp"
#include "content/crypto/Hasher.hpp"
#include "net/UdpCipher.hpp"
#include "varn/crypto/CryptoPrimitives.h"

namespace haylen::net {

UdpHandshake::Key UdpHandshake::makeRandomKey() {
    const std::string bytes = varn::crypto::CryptoPrimitives::randomBytes(Key{}.size());
    Key key{};
    std::ranges::transform(bytes, key.begin(), [](char value) { return static_cast<std::uint8_t>(value); });
    return key;
}

UdpHandshake::Key UdpHandshake::getPublicKey(const Key& secretKey) noexcept {
    Key publicKey{};
    crypto_x25519_public_key(publicKey.data(), secretKey.data());
    return publicKey;
}

std::optional<UdpHandshake::Key> UdpHandshake::exchange(const Key& secretKey, const Key& publicKey) noexcept {
    Key shared{};
    crypto_x25519(shared.data(), secretKey.data(), publicKey.data());
    const Key zeros{};
    if (crypto_verify32(shared.data(), zeros.data()) == 0) {
        return std::nullopt;
    }

    return shared;
}

// Each key is a keyed hash of its label under the hash of every secret and both ephemeral keys, so the keys of the two directions differ and each one holds the whole handshake.
UdpHandshake::Keys UdpHandshake::deriveKeys(const Key& ephemeralSecret, const std::optional<Key>& staticSecret, const Key& clientEphemeral, const Key& serverEphemeral) noexcept {
    Key master{};
    content::Hasher hasher(master.size());
    hasher.updateLabel("haylen udp session");
    hasher.update(ephemeralSecret);
    hasher.updateLabel(staticSecret ? "static" : "ephemeral");
    if (staticSecret) {
        hasher.update(*staticSecret);
    }

    hasher.update(clientEphemeral).update(serverEphemeral);
    hasher.finish(master);

    Keys keys;
    content::Hasher(keys.client.size(), master).updateLabel("client").finish(keys.client);
    content::Hasher(keys.server.size(), master).updateLabel("server").finish(keys.server);
    content::Hasher(keys.resume.size(), master).updateLabel("resume").finish(keys.resume);
    crypto_wipe(master.data(), master.size());
    return keys;
}

UdpProtocol::Cookie UdpHandshake::makeCookie(const Key& secret, std::uint64_t window, std::string_view host, int port, const Key& ephemeral) noexcept {
    std::array<std::uint8_t, 10> numbers{};
    for (std::size_t index = 0; index < 8; ++index) {
        numbers[index] = static_cast<std::uint8_t>(window >> (index * 8));
    }

    numbers[8] = static_cast<std::uint8_t>(port);
    numbers[9] = static_cast<std::uint8_t>(port >> 8);

    UdpProtocol::Cookie cookie{};
    content::Hasher(cookie.size(), secret).updateLabel("haylen udp cookie").update(numbers).updateLabel(host).update(ephemeral).finish(cookie);
    return cookie;
}

UdpProtocol::Proof UdpHandshake::makeProof(const Key& resumeKey, const Key& ephemeral) noexcept {
    UdpProtocol::Proof proof{};
    content::Hasher(proof.size(), resumeKey).updateLabel("haylen udp resume").update(ephemeral).finish(proof);
    return proof;
}

bool UdpHandshake::isEqual(const UdpProtocol::Cookie& value, const UdpProtocol::Cookie& other) noexcept {
    return crypto_verify32(value.data(), other.data()) == 0;
}

bool UdpHandshake::isEqual(const UdpProtocol::Proof& value, const UdpProtocol::Proof& other) noexcept {
    return crypto_verify16(value.data(), other.data()) == 0;
}

void UdpHandshake::sealWelcome(const Key& key, std::span<const std::byte> header, std::span<const std::byte> welcome, std::span<std::byte> sealed) noexcept {
    const content::Aead::Nonce nonce = UdpCipher::makeNonce(0);
    const std::span<std::uint8_t> cipher = UdpCipher::toUnsigned(sealed.first(welcome.size()));
    const content::Aead::Tag tag = content::Aead::seal(key, nonce, UdpCipher::toUnsigned(header), UdpCipher::toUnsigned(welcome), cipher);
    std::ranges::copy(std::as_bytes(std::span(tag)), sealed.subspan(welcome.size()).begin());
}

bool UdpHandshake::openWelcome(const Key& key, std::span<const std::byte> header, std::span<const std::byte> sealed, std::span<std::byte> welcome) noexcept {
    if (sealed.size() != welcome.size() + UdpProtocol::kTagSize) {
        return false;
    }

    content::Aead::Tag tag{};
    std::ranges::copy(UdpCipher::toUnsigned(sealed.subspan(welcome.size())), tag.begin());
    const content::Aead::Nonce nonce = UdpCipher::makeNonce(0);
    return content::Aead::open(key, nonce, UdpCipher::toUnsigned(header), tag, UdpCipher::toUnsigned(sealed.first(welcome.size())), UdpCipher::toUnsigned(welcome));
}

} // namespace haylen::net
