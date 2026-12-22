#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>

#include "haylen/net/MessageFraming.hpp"

// The entry point libFuzzer calls with each input it generates, which reads it as a packet and as a stream that arrives in pieces of the sizes its first byte picks. A read may fail only as bytes that the framing refuses, and every message that a read finds lies inside what arrived.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    using haylen::net::MessageFraming;
    const std::span<const std::byte> bytes = std::as_bytes(std::span(data, size));
    try {
        static_cast<void>(MessageFraming::readPacket(bytes, 1200));
    } catch (const MessageFraming::Error&) {}

    if (bytes.empty()) {
        return 0;
    }

    const std::size_t piece = std::to_integer<std::size_t>(bytes.front()) % 16 + 1;
    MessageFraming::StreamReader reader(4096);
    MessageFraming::Message message;
    try {
        for (std::size_t offset = 1; offset < bytes.size(); offset += piece) {
            reader.append(bytes.subspan(offset, std::min(piece, bytes.size() - offset)));
            while (reader.next(message)) {
                if (message.data.size() > 4096) {
                    std::abort();
                }
            }
        }
    } catch (const MessageFraming::Error&) {}
    return 0;
}
