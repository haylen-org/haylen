#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>

#include "net/quic/WebTransportWire.hpp"

// The entry point libFuzzer calls with each input it generates, which reads it as the header of both kinds of stream, as a datagram, as the payload of a close and as the stream of a session that arrives in pieces of the sizes its first byte picks. A read may fail only as bytes that the wire refuses, and every capsule that a read finds lies inside what arrived.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    using haylen::net::WebTransportWire;
    const std::span<const std::byte> bytes = std::as_bytes(std::span(data, size));
    for (const auto kind : {WebTransportWire::StreamKind::Unidirectional, WebTransportWire::StreamKind::Bidirectional}) {
        WebTransportWire::StreamHeader header;
        try {
            if (WebTransportWire::readStreamHeader(bytes, kind, header) && header.size > bytes.size()) {
                std::abort();
            }
        } catch (const WebTransportWire::Error&) {}
    }

    try {
        static_cast<void>(WebTransportWire::readDatagram(bytes));
    } catch (const WebTransportWire::Error&) {}

    try {
        static_cast<void>(WebTransportWire::readClose(bytes));
    } catch (const WebTransportWire::Error&) {}

    if (bytes.empty()) {
        return 0;
    }

    const std::size_t piece = std::to_integer<std::size_t>(bytes.front()) % 16 + 1;
    WebTransportWire::CapsuleReader reader(4096);
    WebTransportWire::Capsule capsule;
    try {
        for (std::size_t offset = 1; offset < bytes.size(); offset += piece) {
            reader.append(bytes.subspan(offset, std::min(piece, bytes.size() - offset)));
            while (reader.next(capsule)) {
                if (capsule.payload.size() > 4096) {
                    std::abort();
                }
            }
        }
    } catch (const WebTransportWire::Error&) {}
    return 0;
}
