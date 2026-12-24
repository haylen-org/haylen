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

std::vector<std::byte> ConnectToken::sign(std::string_view server, std::int64_t expiresAt, std::span<const std::byte> data, const Key& secretKey) {
    if (server.empty() || server.size() > kMaxServerSize) {
        throw std::invalid_argument(std::format("A connect token names a server of 1 to {} bytes, and the name has {}.", kMaxServerSize, server.size()));
    }

    if (data.size() > kMaxDataSize) {
        throw std::invalid_argument(std::format("A connect token carries at most {} bytes of data, and the data has {}.", kMaxDataSize, data.size()));
    }

    const UdpHandshake::Key nonce = UdpHandshake::makeRandomKey();
    core::ByteWriter writer;
    writer.writeInteger(kVersion);
    writer.writeInteger(expiresAt);
    writer.writeBytes(std::as_bytes(std::span(nonce).first<kNonceSize>()));
    writer.writeInteger(static_cast<std::uint8_t>(server.size()));
    writer.writeBytes(std::as_bytes(std::span(server)));
    writer.writeInteger(static_cast<std::uint16_t>(data.size()));
    writer.writeBytes(data);

    const content::SigningKey signer(secretKey);
    const content::VerifyingKey::Signature signature = signer.sign(UdpCipher::toUnsigned(writer.getBytes()));
    writer.writeBytes(std::as_bytes(std::span(signature)));
    const std::span<const std::byte> bytes = writer.getBytes();
    return {bytes.begin(), bytes.end()};
}

std::vector<std::byte> ConnectToken::signFor(std::string_view server, double expiresIn, std::span<const std::byte> data, const Key& secretKey) {
    if (!std::isfinite(expiresIn) || expiresIn <= 0.0 || expiresIn > kLongestLife) {
        throw std::invalid_argument("A connect token needs a time to expire in \"expiresIn\" of more than 0 seconds and at most 100 years.");
    }

    const auto now = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    return sign(server, now + static_cast<std::int64_t>(std::ceil(expiresIn)), data, secretKey);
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
