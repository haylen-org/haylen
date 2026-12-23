#include "net/StunMessage.hpp"

#include <algorithm>
#include <string>

#include "haylen/core/ByteReader.hpp"
#include "varn/crypto/CryptoPrimitives.h"

namespace haylen::net {

StunMessage::Transaction StunMessage::makeTransaction() {
    Transaction transaction{};
    const std::string bytes = varn::crypto::CryptoPrimitives::randomBytes(transaction.size());
    std::ranges::copy(bytes, transaction.begin());
    return transaction;
}

void StunMessage::writeHeader(core::ByteWriter& writer, std::uint16_t type, std::size_t size, const Transaction& transaction) {
    writer.writeInteger(type);
    writer.writeInteger(static_cast<std::uint16_t>(size));
    writer.writeInteger(kCookie);
    writer.writeBytes(std::as_bytes(std::span(transaction)));
}

void StunMessage::writeRequest(core::ByteWriter& output, const Transaction& transaction) {
    constexpr std::size_t kPadding = kMaxAnswerSize - kHeaderSize - kAttributeHeaderSize;
    std::string software = "Haylen";
    software.resize(kPadding, ' ');

    core::ByteWriter writer(core::ByteOrder::Big);
    writeHeader(writer, kRequest, kAttributeHeaderSize + kPadding, transaction);
    writer.writeInteger(kSoftware);
    writer.writeInteger(static_cast<std::uint16_t>(kPadding));
    writer.writeBytes(std::as_bytes(std::span(software)));
    output.writeBytes(writer.getBytes());
}

void StunMessage::writeAnswer(core::ByteWriter& output, const Transaction& transaction, const NetworkEndpoint& seen) {
    const bool v6 = seen.address.family == NetworkAddress::Family::V6;
    const std::size_t addressSize = v6 ? 16 : 4;
    const NetworkAddress masked = mask(seen.address, transaction);

    core::ByteWriter writer(core::ByteOrder::Big);
    writeHeader(writer, kAnswer, kAttributeHeaderSize + 4 + addressSize, transaction);
    writer.writeInteger(kXorMappedAddress);
    writer.writeInteger(static_cast<std::uint16_t>(4 + addressSize));
    writer.writeInteger(std::uint8_t{0});
    writer.writeInteger(v6 ? kFamilyV6 : kFamilyV4);
    writer.writeInteger(static_cast<std::uint16_t>(seen.port ^ (kCookie >> 16U)));
    writer.writeBytes(std::as_bytes(std::span(masked.bytes).first(addressSize)));
    output.writeBytes(writer.getBytes());
}

std::optional<StunMessage::Transaction> StunMessage::readHeader(std::span<const std::byte> packet, std::uint16_t type) noexcept {
    if (packet.size() < kHeaderSize) {
        return std::nullopt;
    }

    core::ByteReader reader(packet, core::ByteOrder::Big);
    const auto readType = reader.readInteger<std::uint16_t>();
    const auto size = reader.readInteger<std::uint16_t>();
    const auto cookie = reader.readInteger<std::uint32_t>();
    if (readType != type || cookie != kCookie || size != packet.size() - kHeaderSize || size % 4 != 0) {
        return std::nullopt;
    }

    Transaction transaction{};
    std::ranges::copy(reader.readBytes(transaction.size()), std::as_writable_bytes(std::span(transaction)).begin());
    return transaction;
}

std::optional<StunMessage::Transaction> StunMessage::readRequest(std::span<const std::byte> packet) noexcept {
    return packet.size() < kMaxAnswerSize ? std::nullopt : readHeader(packet, kRequest);
}

// Each attribute has its type, its size and its bytes, which zeros fill up to a multiple of four.
std::optional<NetworkEndpoint> StunMessage::readAnswer(std::span<const std::byte> packet, const Transaction& transaction) noexcept {
    if (readHeader(packet, kAnswer) != transaction) {
        return std::nullopt;
    }

    core::ByteReader reader(packet, core::ByteOrder::Big);
    reader.skip(kHeaderSize);
    while (reader.getRemaining() >= kAttributeHeaderSize) {
        const auto type = reader.readInteger<std::uint16_t>();
        const auto size = reader.readInteger<std::uint16_t>();
        const std::size_t filled = (std::size_t{size} + 3) / 4 * 4;
        if (filled > reader.getRemaining()) {
            return std::nullopt;
        }

        if (type != kXorMappedAddress) {
            reader.skip(filled);
            continue;
        }

        const bool v4 = size == 8;
        if (!v4 && size != 20) {
            return std::nullopt;
        }

        reader.skip(1);
        const auto family = reader.readInteger<std::uint8_t>();
        const auto port = reader.readInteger<std::uint16_t>();
        if (family != (v4 ? kFamilyV4 : kFamilyV6)) {
            return std::nullopt;
        }

        NetworkAddress masked{.family = v4 ? NetworkAddress::Family::V4 : NetworkAddress::Family::V6};
        std::ranges::copy(reader.readBytes(v4 ? 4 : 16), std::as_writable_bytes(std::span(masked.bytes)).begin());
        return NetworkEndpoint{.address = mask(masked, transaction), .port = static_cast<std::uint16_t>(port ^ (kCookie >> 16U))};
    }

    return std::nullopt;
}

NetworkAddress StunMessage::mask(const NetworkAddress& address, const Transaction& transaction) noexcept {
    std::array<std::uint8_t, 16> key{0x21, 0x12, 0xA4, 0x42};
    std::ranges::copy(transaction, key.begin() + 4);

    NetworkAddress masked = address;
    const std::size_t size = address.family == NetworkAddress::Family::V6 ? 16 : 4;
    for (std::size_t index = 0; index < size; ++index) {
        masked.bytes[index] ^= key[index];
    }

    return masked;
}

} // namespace haylen::net
