#include "net/UdpProtocol.hpp"

#include <algorithm>
#include <stdexcept>

#include "haylen/core/ByteReader.hpp"

namespace haylen::net {

void UdpProtocol::writeHello(core::ByteWriter& writer, const Hello& hello) {
    const std::size_t start = writer.size();
    writer.writeInteger(static_cast<std::uint8_t>(Kind::Hello));
    writer.writeInteger(kMagic);
    writer.writeInteger(hello.version);
    writeArray(writer, hello.ephemeral);
    writer.writeInteger(hello.flags);
    writeArray(writer, hello.cookie);
    writer.writeInteger(hello.resume);
    writeArray(writer, hello.proof);
    writer.writeInteger(static_cast<std::uint16_t>(hello.token.size()));
    writer.writeBytes(hello.token);

    const std::array<std::byte, kMaxPacketSize> zeros{};
    writer.writeBytes(std::span(zeros).first(kMaxPacketSize - (writer.size() - start)));
}

void UdpProtocol::writeChallenge(core::ByteWriter& writer, const Challenge& challenge) {
    writer.writeInteger(static_cast<std::uint8_t>(Kind::Challenge));
    writeArray(writer, challenge.ephemeral);
    writeArray(writer, challenge.cookie);
}

void UdpProtocol::writeAccept(core::ByteWriter& writer, const Accept& accept) {
    writer.writeInteger(static_cast<std::uint8_t>(Kind::Accept));
    writeArray(writer, accept.ephemeral);
    writeArray(writer, accept.serverEphemeral);
    writer.writeBytes(accept.sealed);
}

void UdpProtocol::writeRefuse(core::ByteWriter& writer, const Refuse& refuse) {
    writer.writeInteger(static_cast<std::uint8_t>(Kind::Refuse));
    writeArray(writer, refuse.ephemeral);
    writer.writeInteger(static_cast<std::uint8_t>(refuse.reason));
}

void UdpProtocol::writeWelcome(core::ByteWriter& writer, const Welcome& welcome) {
    writer.writeInteger(welcome.connection);
    writer.writeInteger(welcome.player);
    writer.writeInteger(welcome.server);
    writer.writeInteger(welcome.maxMessageSize);
}

void UdpProtocol::writeSealedHeader(core::ByteWriter& writer, const Sealed& sealed) {
    writer.writeInteger(static_cast<std::uint8_t>(sealed.kind));
    writer.writeInteger(sealed.connection);
    writer.writeInteger(sealed.counter);
}

std::optional<UdpProtocol::Kind> UdpProtocol::readKind(std::span<const std::byte> packet) noexcept {
    if (packet.empty()) {
        return std::nullopt;
    }

    const auto kind = static_cast<std::uint8_t>(packet[0]);
    if (kind < static_cast<std::uint8_t>(Kind::Hello) || kind > static_cast<std::uint8_t>(Kind::Probe)) {
        return std::nullopt;
    }

    return static_cast<Kind>(kind);
}

// Every version of the protocol opens its hello with the magic, the version and the ephemeral key, so a server refuses a client of another version with the key that the client waits for, and leaves the rest unread.
std::optional<UdpProtocol::Hello> UdpProtocol::readHello(std::span<const std::byte> packet) noexcept {
    try {
        core::ByteReader reader(packet);
        reader.skip(1);
        if (reader.readInteger<std::uint32_t>() != kMagic) {
            return std::nullopt;
        }

        Hello hello;
        hello.version = reader.readInteger<std::uint8_t>();
        readArray(reader, hello.ephemeral);
        if (hello.version != kVersion) {
            return hello;
        }

        if (packet.size() != kMaxPacketSize) {
            return std::nullopt;
        }

        hello.flags = reader.readInteger<std::uint8_t>();
        readArray(reader, hello.cookie);
        hello.resume = reader.readInteger<std::uint64_t>();
        readArray(reader, hello.proof);
        const auto tokenSize = reader.readInteger<std::uint16_t>();
        if (tokenSize > kMaxTokenSize) {
            return std::nullopt;
        }

        hello.token = reader.readBytes(tokenSize);
        return hello;
    } catch (const std::invalid_argument&) {
        return std::nullopt;
    }
}

std::optional<UdpProtocol::Challenge> UdpProtocol::readChallenge(std::span<const std::byte> packet) noexcept {
    if (packet.size() != kChallengeSize) {
        return std::nullopt;
    }

    core::ByteReader reader(packet);
    reader.skip(1);
    Challenge challenge;
    readArray(reader, challenge.ephemeral);
    readArray(reader, challenge.cookie);
    return challenge;
}

std::optional<UdpProtocol::Accept> UdpProtocol::readAccept(std::span<const std::byte> packet) noexcept {
    if (packet.size() != kAcceptSize) {
        return std::nullopt;
    }

    core::ByteReader reader(packet);
    reader.skip(1);
    Accept accept;
    readArray(reader, accept.ephemeral);
    readArray(reader, accept.serverEphemeral);
    accept.sealed = reader.readBytes(kWelcomeSize + kTagSize);
    return accept;
}

std::optional<UdpProtocol::Refuse> UdpProtocol::readRefuse(std::span<const std::byte> packet) noexcept {
    if (packet.size() != kRefuseSize) {
        return std::nullopt;
    }

    core::ByteReader reader(packet);
    reader.skip(1);
    Refuse refuse;
    readArray(reader, refuse.ephemeral);
    const auto reason = reader.readInteger<std::uint8_t>();
    if (reason < static_cast<std::uint8_t>(Refusal::Full) || reason > static_cast<std::uint8_t>(Refusal::NoServerKey)) {
        return std::nullopt;
    }

    refuse.reason = static_cast<Refusal>(reason);
    return refuse;
}

std::optional<UdpProtocol::Welcome> UdpProtocol::readWelcome(std::span<const std::byte> bytes) noexcept {
    if (bytes.size() != kWelcomeSize) {
        return std::nullopt;
    }

    core::ByteReader reader(bytes);
    Welcome welcome;
    welcome.connection = reader.readInteger<std::uint64_t>();
    welcome.player = reader.readInteger<std::uint32_t>();
    welcome.server = reader.readInteger<std::uint32_t>();
    welcome.maxMessageSize = reader.readInteger<std::uint32_t>();
    return welcome;
}

void UdpProtocol::writeProbe(core::ByteWriter& writer, std::uint64_t connection, const Probe& probe) {
    writer.writeInteger(static_cast<std::uint8_t>(Kind::Probe));
    writer.writeInteger(connection);
    writer.writeInteger(probe.path);
    writer.writeInteger(probe.heard);
}

std::optional<UdpProtocol::Probe> UdpProtocol::readProbe(std::span<const std::byte> packet) noexcept {
    if (packet.size() != kConnectionHeaderSize + 2) {
        return std::nullopt;
    }

    const std::span<const std::byte> body = packet.subspan(kConnectionHeaderSize);
    return Probe{.path = static_cast<std::uint8_t>(body[0]), .heard = static_cast<std::uint8_t>(body[1])};
}

std::optional<UdpProtocol::Sealed> UdpProtocol::readSealedHeader(std::span<const std::byte> packet) noexcept {
    const std::optional<Kind> kind = readKind(packet);
    if (kind != Kind::Data && kind != Kind::Disconnect && kind != Kind::Probe) {
        return std::nullopt;
    }

    if (packet.size() < kSealedHeaderSize + kTagSize || packet.size() > kMaxPacketSize) {
        return std::nullopt;
    }

    core::ByteReader reader(packet);
    reader.skip(1);
    Sealed sealed;
    sealed.kind = *kind;
    sealed.connection = reader.readInteger<std::uint64_t>();
    sealed.counter = reader.readInteger<std::uint64_t>();
    return sealed;
}

void UdpProtocol::writeArray(core::ByteWriter& writer, std::span<const std::uint8_t> bytes) {
    writer.writeBytes(std::as_bytes(bytes));
}

void UdpProtocol::readArray(core::ByteReader& reader, std::span<std::uint8_t> output) {
    const std::span<const std::byte> bytes = reader.readBytes(output.size());
    std::ranges::transform(bytes, output.begin(), [](std::byte value) { return static_cast<std::uint8_t>(value); });
}

} // namespace haylen::net
