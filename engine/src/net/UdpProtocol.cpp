#include "net/UdpProtocol.hpp"

#include <stdexcept>

#include "haylen/core/ByteReader.hpp"

namespace haylen::net {

void UdpProtocol::writeConnect(core::ByteWriter& writer, std::uint64_t token, std::uint64_t resume) {
    writer.writeInteger(static_cast<std::uint8_t>(Kind::Connect));
    writer.writeInteger(kMagic);
    writer.writeInteger(kVersion);
    writer.writeInteger(token);
    writer.writeInteger(resume);
}

void UdpProtocol::writeAccept(core::ByteWriter& writer, const Accept& accept) {
    writer.writeInteger(static_cast<std::uint8_t>(Kind::Accept));
    writer.writeInteger(accept.token);
    writer.writeInteger(accept.connection);
    writer.writeInteger(accept.player);
    writer.writeInteger(accept.server);
    writer.writeInteger(accept.maxMessageSize);
}

void UdpProtocol::writeRefuse(core::ByteWriter& writer, const Refuse& refuse) {
    writer.writeInteger(static_cast<std::uint8_t>(Kind::Refuse));
    writer.writeInteger(refuse.token);
    writer.writeInteger(static_cast<std::uint8_t>(refuse.reason));
}

void UdpProtocol::writeDisconnect(core::ByteWriter& writer, std::uint64_t connection) {
    writer.writeInteger(static_cast<std::uint8_t>(Kind::Disconnect));
    writer.writeInteger(connection);
}

std::optional<UdpProtocol::Kind> UdpProtocol::readKind(std::span<const std::byte> packet) noexcept {
    if (packet.empty()) {
        return std::nullopt;
    }

    const auto kind = static_cast<std::uint8_t>(packet[0]);
    if (kind < static_cast<std::uint8_t>(Kind::Connect) || kind > static_cast<std::uint8_t>(Kind::Disconnect)) {
        return std::nullopt;
    }

    return static_cast<Kind>(kind);
}

// Every version of the protocol opens its connect packet with the magic, the version and the token, so a server refuses a client of another version with the token that the client waits for, and leaves the rest unread.
std::optional<UdpProtocol::Connect> UdpProtocol::readConnect(std::span<const std::byte> packet) noexcept {
    try {
        core::ByteReader reader(packet);
        reader.skip(1);
        Connect connect;
        connect.magic = reader.readInteger<std::uint32_t>();
        if (connect.magic != kMagic) {
            return std::nullopt;
        }

        connect.version = reader.readInteger<std::uint8_t>();
        connect.token = reader.readInteger<std::uint64_t>();
        if (connect.version != kVersion) {
            return connect;
        }

        connect.resume = reader.readInteger<std::uint64_t>();
        return connect;
    } catch (const std::invalid_argument&) {
        return std::nullopt;
    }
}

std::optional<UdpProtocol::Accept> UdpProtocol::readAccept(std::span<const std::byte> packet) noexcept {
    try {
        core::ByteReader reader(packet);
        reader.skip(1);
        Accept accept;
        accept.token = reader.readInteger<std::uint64_t>();
        accept.connection = reader.readInteger<std::uint64_t>();
        accept.player = reader.readInteger<std::uint32_t>();
        accept.server = reader.readInteger<std::uint32_t>();
        accept.maxMessageSize = reader.readInteger<std::uint32_t>();
        return accept;
    } catch (const std::invalid_argument&) {
        return std::nullopt;
    }
}

std::optional<UdpProtocol::Refuse> UdpProtocol::readRefuse(std::span<const std::byte> packet) noexcept {
    try {
        core::ByteReader reader(packet);
        reader.skip(1);
        Refuse refuse;
        refuse.token = reader.readInteger<std::uint64_t>();
        const auto reason = reader.readInteger<std::uint8_t>();
        if (reason < static_cast<std::uint8_t>(Refusal::Full) || reason > static_cast<std::uint8_t>(Refusal::Unknown)) {
            return std::nullopt;
        }

        refuse.reason = static_cast<Refusal>(reason);
        return refuse;
    } catch (const std::invalid_argument&) {
        return std::nullopt;
    }
}

std::optional<std::uint64_t> UdpProtocol::readConnection(std::span<const std::byte> packet) noexcept {
    try {
        core::ByteReader reader(packet);
        reader.skip(1);
        return reader.readInteger<std::uint64_t>();
    } catch (const std::invalid_argument&) {
        return std::nullopt;
    }
}

} // namespace haylen::net
