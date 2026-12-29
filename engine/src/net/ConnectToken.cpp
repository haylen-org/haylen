#include "haylen/net/ConnectToken.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include <stdexcept>

#include "content/crypto/SigningKey.hpp"
#include "content/crypto/VerifyingKey.hpp"
#include "haylen/core/ByteReader.hpp"
#include "haylen/core/ByteWriter.hpp"
#include "net/UdpCipher.hpp"
#include "net/UdpHandshake.hpp"

namespace haylen::net {

ConnectToken::KeyPair ConnectToken::makeKeyPair() {
    KeyPair pair;
    pair.secretKey = UdpHandshake::makeRandomKey();
    const content::SigningKey signer(pair.secretKey);
    std::ranges::copy(signer.getVerifyingKey().getBytes(), pair.publicKey.begin());
    return pair;
}

std::vector<std::byte> ConnectToken::sign(const Key& secretKey, const Options& options) {
    if (options.server.empty() || options.server.size() > kMaxServerSize) {
        throw std::invalid_argument(std::format("A connect token names a server of 1 to {} bytes, and the name has {}.", kMaxServerSize, options.server.size()));
    }

    if (options.data.size() > kMaxDataSize) {
        throw std::invalid_argument(std::format("A connect token carries at most {} bytes of data, and the data has {}.", kMaxDataSize, options.data.size()));
    }

    const UdpHandshake::Key nonce = UdpHandshake::makeRandomKey();
    core::ByteWriter writer;
    writer.writeInteger(kVersion);
    writer.writeInteger(options.expiresAt);
    writer.writeBytes(std::as_bytes(std::span(nonce).first<kNonceSize>()));
    writer.writeInteger(static_cast<std::uint8_t>(options.server.size()));
    writer.writeBytes(std::as_bytes(std::span(options.server)));
    writer.writeInteger(static_cast<std::uint16_t>(options.data.size()));
    writer.writeBytes(options.data);

    const content::SigningKey signer(secretKey);
    const content::VerifyingKey::Signature signature = signer.sign(UdpCipher::toUnsigned(writer.getBytes()));
    writer.writeBytes(std::as_bytes(std::span(signature)));
    const std::span<const std::byte> bytes = writer.getBytes();
    return {bytes.begin(), bytes.end()};
}

std::int64_t ConnectToken::getExpiry(double expiresIn) {
    if (!std::isfinite(expiresIn) || expiresIn <= 0.0 || expiresIn > kLongestLife) {
        throw std::invalid_argument("A connect token needs a time to expire in \"expiresIn\" of more than 0 seconds and at most 100 years.");
    }

    const auto now = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    return now + static_cast<std::int64_t>(std::ceil(expiresIn));
}

// The sizes must add up to the whole token before the signature is checked, so no byte of the token is left out of what the signature covers.
std::optional<ConnectToken::Claims> ConnectToken::verify(std::span<const std::byte> token, const Key& publicKey) {
    if (token.size() < kSignatureSize || token.size() > kMaxSize) {
        return std::nullopt;
    }

    const std::span<const std::byte> body = token.first(token.size() - kSignatureSize);
    try {
        core::ByteReader reader(body);
        if (reader.readInteger<std::uint8_t>() != kVersion) {
            return std::nullopt;
        }

        Claims claims;
        claims.expiresAt = reader.readInteger<std::int64_t>();
        std::ranges::copy(UdpCipher::toUnsigned(reader.readBytes(kNonceSize)), claims.nonce.begin());
        const auto serverSize = reader.readInteger<std::uint8_t>();
        const std::span<const std::byte> server = reader.readBytes(serverSize);
        const auto dataSize = reader.readInteger<std::uint16_t>();
        const std::span<const std::byte> data = reader.readBytes(dataSize);
        if (reader.getRemaining() != 0 || serverSize == 0) {
            return std::nullopt;
        }

        content::VerifyingKey::Signature signature{};
        std::ranges::copy(UdpCipher::toUnsigned(token.last(kSignatureSize)), signature.begin());
        if (!content::VerifyingKey(publicKey).verify(UdpCipher::toUnsigned(body), signature)) {
            return std::nullopt;
        }

        claims.server.assign(reinterpret_cast<const char*>(server.data()), server.size());
        claims.data.assign(data.begin(), data.end());
        return claims;
    } catch (const std::invalid_argument&) {
        return std::nullopt;
    }
}

} // namespace haylen::net
