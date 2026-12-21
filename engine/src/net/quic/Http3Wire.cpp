#include "net/quic/Http3Wire.hpp"

#include <unordered_set>

#include "net/quic/QuicVarint.hpp"

namespace haylen::net {

Http3Wire::Error::Error(Problem value) : std::invalid_argument(value == Problem::FrameSize ? "The HTTP/3 connection carried a frame larger than the ones that Haylen takes." : "The HTTP/3 connection carried data that is damaged or was not made by an HTTP/3 peer."), problem(value) {}

std::uint64_t Http3Wire::Error::getCode() const noexcept {
    switch (problem) {
    case Problem::FrameSize:
        return kExcessiveLoad;
    case Problem::Reserved:
        return kFrameUnexpected;
    case Problem::Settings:
        return kSettingsError;
    case Problem::Goaway:
    case Problem::Frame:
        return kFrameError;
    }
    return kFrameError;
}

void Http3Wire::FrameReader::append(std::span<const std::byte> data) {
    if (start > 0) {
        bytes.erase(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(start));
        start = 0;
    }

    bytes.insert(bytes.end(), data.begin(), data.end());
}

// A frame is its type, the length of its payload and its payload, so a length larger than the largest frame and a type of HTTP/2 fail before the payload arrives.
bool Http3Wire::FrameReader::next(Frame& frame) {
    const std::span<const std::byte> waiting = std::span<const std::byte>(bytes).subspan(start);
    std::uint64_t type = 0;
    const std::size_t typeSize = QuicVarint::read(waiting, type);
    if (typeSize == 0) {
        return false;
    }

    if (isReserved(type)) {
        throw Error(Error::Problem::Reserved);
    }

    std::uint64_t length = 0;
    const std::size_t lengthSize = QuicVarint::read(waiting.subspan(typeSize), length);
    if (lengthSize == 0) {
        return false;
    }

    if (length > maxFrameSize) {
        throw Error(Error::Problem::FrameSize);
    }

    const std::size_t headerSize = typeSize + lengthSize;
    if (waiting.size() - headerSize < length) {
        return false;
    }

    frame.type = type;
    frame.payload = waiting.subspan(headerSize, static_cast<std::size_t>(length));
    start += headerSize + static_cast<std::size_t>(length);
    return true;
}

void Http3Wire::writeFrame(std::vector<std::byte>& output, std::uint64_t type, std::span<const std::byte> payload) {
    QuicVarint::write(output, type);
    QuicVarint::write(output, payload.size());
    output.insert(output.end(), payload.begin(), payload.end());
}

void Http3Wire::writeStreamType(std::vector<std::byte>& output, std::uint64_t type) {
    QuicVarint::write(output, type);
}

// The engine keeps no dynamic table, so it announces a capacity of 0 and no blocked streams, which are the defaults, and leaves both out.
void Http3Wire::writeSettings(std::vector<std::byte>& output, const Settings& settings) {
    std::vector<std::byte> payload;
    if (settings.maxFieldSectionSize.has_value()) {
        writeSetting(payload, kMaxFieldSectionSize, *settings.maxFieldSectionSize);
    }

    writeSetting(payload, kEnableConnectProtocol, settings.enableConnectProtocol ? 1 : 0);
    writeSetting(payload, kH3Datagram, settings.datagrams ? 1 : 0);
    writeSetting(payload, kWebTransportEnabled, settings.webTransportEnabled ? 1 : 0);
    writeSetting(payload, kWebTransportMaxSessions, settings.webTransportMaxSessions);
    writeSetting(payload, kEnableWebTransport, settings.enableWebTransport ? 1 : 0);
    writeSetting(payload, kWebTransportInitialMaxStreamsUnidirectional, settings.webTransportMaxStreamsUnidirectional);
    writeSetting(payload, kWebTransportInitialMaxStreamsBidirectional, settings.webTransportMaxStreamsBidirectional);
    writeSetting(payload, kWebTransportInitialMaxData, settings.webTransportMaxData);
    writeFrame(output, kSettingsFrame, payload);
}

Http3Wire::Settings Http3Wire::readSettings(std::span<const std::byte> payload) {
    Settings settings;
    std::unordered_set<std::uint64_t> seen;
    std::size_t offset = 0;
    while (offset < payload.size()) {
        std::uint64_t id = 0;
        const std::size_t idSize = QuicVarint::read(payload.subspan(offset), id);
        if (idSize == 0) {
            throw Error(Error::Problem::Frame);
        }

        std::uint64_t value = 0;
        const std::size_t valueSize = QuicVarint::read(payload.subspan(offset + idSize), value);
        if (valueSize == 0) {
            throw Error(Error::Problem::Frame);
        }

        offset += idSize + valueSize;
        // The identifiers of the settings of HTTP/2 that HTTP/3 leaves out are errors, and so is a setting that repeats.
        if ((id >= 0x02 && id <= 0x05) || id == 0x00 || !seen.insert(id).second) {
            throw Error(Error::Problem::Settings);
        }

        switch (id) {
        case kQpackMaxTableCapacity:
            settings.qpackMaxTableCapacity = value;
            break;
        case kMaxFieldSectionSize:
            settings.maxFieldSectionSize = value;
            break;
        case kQpackBlockedStreams:
            settings.qpackBlockedStreams = value;
            break;
        case kEnableConnectProtocol:
            settings.enableConnectProtocol = readFlag(value);
            break;
        case kH3Datagram:
            settings.datagrams = readFlag(value);
            break;
        case kWebTransportEnabled:
            settings.webTransportEnabled = readFlag(value);
            break;
        case kWebTransportMaxSessions:
            settings.webTransportMaxSessions = value;
            break;
        case kEnableWebTransport:
            settings.enableWebTransport = readFlag(value);
            break;
        case kWebTransportInitialMaxStreamsUnidirectional:
            settings.webTransportMaxStreamsUnidirectional = value;
            break;
        case kWebTransportInitialMaxStreamsBidirectional:
            settings.webTransportMaxStreamsBidirectional = value;
            break;
        case kWebTransportInitialMaxData:
            settings.webTransportMaxData = value;
            break;
        default:
            break;
        }
    }

    return settings;
}

void Http3Wire::writeGoaway(std::vector<std::byte>& output, std::uint64_t id) {
    std::vector<std::byte> payload;
    QuicVarint::write(payload, id);
    writeFrame(output, kGoawayFrame, payload);
}

std::uint64_t Http3Wire::readGoaway(std::span<const std::byte> payload) {
    std::uint64_t id = 0;
    const std::size_t size = QuicVarint::read(payload, id);
    if (size == 0 || size != payload.size()) {
        throw Error(Error::Problem::Goaway);
    }

    return id;
}

std::optional<Http3Wire::Draft> Http3Wire::chooseDraft(const Settings& peer, bool resetStreamAt) noexcept {
    if (!peer.enableConnectProtocol || !peer.datagrams) {
        return std::nullopt;
    }

    if (peer.webTransportEnabled && resetStreamAt) {
        return Draft::Draft17;
    }

    if (peer.webTransportMaxSessions > 0) {
        return Draft::Draft07;
    }

    if (peer.enableWebTransport) {
        return Draft::Draft02;
    }

    return std::nullopt;
}

// The types of the frames of HTTP/2 that HTTP/3 has no use for.
bool Http3Wire::isReserved(std::uint64_t type) noexcept {
    return type == 0x02 || type == 0x06 || type == 0x08 || type == 0x09;
}

void Http3Wire::writeSetting(std::vector<std::byte>& payload, std::uint64_t id, std::uint64_t value) {
    QuicVarint::write(payload, id);
    QuicVarint::write(payload, value);
}

bool Http3Wire::readFlag(std::uint64_t value) {
    if (value > 1) {
        throw Error(Error::Problem::Settings);
    }

    return value == 1;
}

} // namespace haylen::net
