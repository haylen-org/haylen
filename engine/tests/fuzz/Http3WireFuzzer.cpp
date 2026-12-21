#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>

#include "net/quic/Http3Wire.hpp"

// The entry point libFuzzer calls with each input it generates, which reads it as the payload of the settings and of a frame that ends a connection, and as a stream of frames that arrives in pieces of the sizes its first byte picks. A read may fail only as bytes that the wire refuses, and every frame that a read finds fits the largest one.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    using haylen::net::Http3Wire;
    const std::span<const std::byte> bytes = std::as_bytes(std::span(data, size));
    try {
        static_cast<void>(Http3Wire::readSettings(bytes));
    } catch (const Http3Wire::Error&) {}

    try {
        static_cast<void>(Http3Wire::readGoaway(bytes));
    } catch (const Http3Wire::Error&) {}

    if (bytes.empty()) {
        return 0;
    }

    const std::size_t piece = std::to_integer<std::size_t>(bytes.front()) % 16 + 1;
    Http3Wire::FrameReader reader(4096);
    Http3Wire::Frame frame;
    try {
        for (std::size_t offset = 1; offset < bytes.size(); offset += piece) {
            reader.append(bytes.subspan(offset, std::min(piece, bytes.size() - offset)));
            while (reader.next(frame)) {
                if (frame.payload.size() > 4096) {
                    std::abort();
                }
            }
        }
    } catch (const Http3Wire::Error&) {}
    return 0;
}
