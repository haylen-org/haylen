#include "net/quic/WebTransportWire.hpp"

#include <algorithm>
#include <format>

#include "net/quic/QuicVarint.hpp"

namespace haylen::net {

WebTransportWire::Error::Error(Problem value, std::uint64_t size, std::uint64_t maxSize) : std::invalid_argument(describe(value, size, maxSize)), problem(value) {}

std::string WebTransportWire::Error::describe(Problem value, std::uint64_t size, std::uint64_t maxSize) {
    if (value == Problem::CapsuleSize) {
        return std::format("The WebTransport connection carried a capsule of {} bytes, larger than the {} bytes that it takes.", size, maxSize);
    }

    return "The WebTransport connection carried data that is damaged or was not made by a WebTransport peer.";
}

void WebTransportWire::CapsuleReader::append(std::span<const std::byte> data) {
    if (start > 0) {
        bytes.erase(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(start));
        start = 0;
    }

    bytes.insert(bytes.end(), data.begin(), data.end());
}

// A capsule is its type, the length of its payload and its payload, so a length larger than the largest capsule fails before its bytes arrive.
bool WebTransportWire::CapsuleReader::next(Capsule& capsule) {
    const std::span<const std::byte> waiting = std::span<const std::byte>(bytes).subspan(start);
    std::uint64_t type = 0;
    const std::size_t typeSize = QuicVarint::read(waiting, type);
    if (typeSize == 0) {
        return false;
    }

    std::uint64_t length = 0;
    const std::size_t lengthSize = QuicVarint::read(waiting.subspan(typeSize), length);
    if (lengthSize == 0) {
        return false;
    }

    if (length > maxCapsuleSize) {
        throw Error(Error::Problem::CapsuleSize, length, maxCapsuleSize);
    }

    const std::size_t headerSize = typeSize + lengthSize;
    if (waiting.size() - headerSize < length) {
        return false;
    }

    capsule.type = type;
    capsule.payload = waiting.subspan(headerSize, static_cast<std::size_t>(length));
    start += headerSize + static_cast<std::size_t>(length);
    return true;
}

bool WebTransportWire::isSession(std::uint64_t session) noexcept {
    return session % 4 == 0;
}

void WebTransportWire::writeStreamHeader(std::vector<std::byte>& output, StreamKind kind, std::uint64_t session) {
    QuicVarint::write(output, kind == StreamKind::Unidirectional ? kUnidirectionalStreamType : kBidirectionalSignal);
    QuicVarint::write(output, session);
}

bool WebTransportWire::readStreamHeader(std::span<const std::byte> bytes, StreamKind kind, StreamHeader& header) {
    std::uint64_t type = 0;
    const std::size_t typeSize = QuicVarint::read(bytes, type);
    if (typeSize == 0) {
        return false;
    }

    const std::uint64_t expected = kind == StreamKind::Unidirectional ? kUnidirectionalStreamType : kBidirectionalSignal;
    if (type != expected) {
        header = StreamHeader{};
        return true;
    }

    std::uint64_t session = 0;
    const std::size_t sessionSize = QuicVarint::read(bytes.subspan(typeSize), session);
    if (sessionSize == 0) {
        return false;
    }

    if (!isSession(session)) {
        throw Error(Error::Problem::Session, 0, 0);
    }

    header = StreamHeader{.webTransport = true, .session = session, .size = typeSize + sessionSize};
    return true;
}

void WebTransportWire::writeDatagram(std::vector<std::byte>& output, std::uint64_t session, std::span<const std::byte> payload) {
    QuicVarint::write(output, session / 4);
    output.insert(output.end(), payload.begin(), payload.end());
}

// The quarter stream ID of a datagram is at most 2 to the 60 minus 1, since every stream ID is below 2 to the 62.
WebTransportWire::Datagram WebTransportWire::readDatagram(std::span<const std::byte> datagram) {
    std::uint64_t quarter = 0;
    const std::size_t size = QuicVarint::read(datagram, quarter);
    if (size == 0 || quarter > (QuicVarint::kMax >> 2U)) {
        throw Error(Error::Problem::Datagram, 0, 0);
    }

    return Datagram{.session = quarter * 4, .payload = datagram.subspan(size)};
}

void WebTransportWire::writeCapsule(std::vector<std::byte>& output, std::uint64_t type, std::span<const std::byte> payload) {
    QuicVarint::write(output, type);
    QuicVarint::write(output, payload.size());
    output.insert(output.end(), payload.begin(), payload.end());
}

void WebTransportWire::writeClose(std::vector<std::byte>& output, const Close& close) {
    std::size_t reasonSize = std::min(close.reason.size(), kMaxCloseReason);
    while (reasonSize < close.reason.size() && reasonSize > 0 && (static_cast<unsigned char>(close.reason[reasonSize]) & 0xC0U) == 0x80U) {
        --reasonSize;
    }

    std::vector<std::byte> payload;
    payload.reserve(4 + reasonSize);
    for (int shift = 24; shift >= 0; shift -= 8) {
        payload.push_back(static_cast<std::byte>((close.code >> static_cast<unsigned>(shift)) & 0xFFU));
    }

    const auto reason = std::as_bytes(std::span(close.reason)).first(reasonSize);
    payload.insert(payload.end(), reason.begin(), reason.end());
    writeCapsule(output, kCloseSessionCapsule, payload);
}

WebTransportWire::Close WebTransportWire::readClose(std::span<const std::byte> payload) {
    if (payload.size() < 4 || payload.size() - 4 > kMaxCloseReason) {
        throw Error(Error::Problem::Close, 0, 0);
    }

    Close close;
    for (std::size_t index = 0; index < 4; ++index) {
        close.code = (close.code << 8U) | std::to_integer<std::uint32_t>(payload[index]);
    }

    const std::span<const std::byte> reason = payload.subspan(4);
    close.reason.assign(reinterpret_cast<const char*>(reason.data()), reason.size());
    return close;
}

std::uint64_t WebTransportWire::toHttp3Error(std::uint32_t code) noexcept {
    return kFirstApplicationError + code + code / 0x1E;
}

std::optional<std::uint32_t> WebTransportWire::fromHttp3Error(std::uint64_t code) noexcept {
    if (code < kFirstApplicationError || code > kLastApplicationError || (code - 0x21) % 0x1F == 0) {
        return std::nullopt;
    }

    const std::uint64_t shifted = code - kFirstApplicationError;
    return static_cast<std::uint32_t>(shifted - shifted / 0x1F);
}

} // namespace haylen::net
