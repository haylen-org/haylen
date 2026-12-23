#include "net/BitReader.hpp"

#include <algorithm>

#include "haylen/net/Failure.hpp"

namespace haylen::net {

std::uint32_t BitReader::read(unsigned bits) {
    if (bits > (bytes.size() * 8) - position) {
        throwDamaged();
    }

    std::uint32_t value = 0;
    unsigned filled = 0;
    while (filled < bits) {
        const auto offset = static_cast<unsigned>(position % 8);
        const unsigned taken = std::min(8 - offset, bits - filled);
        const std::uint32_t part = (static_cast<std::uint32_t>(bytes[position / 8]) >> offset) & ((1U << taken) - 1U);
        value |= part << filled;
        filled += taken;
        position += taken;
    }

    return value;
}

std::uint32_t BitReader::readNumber() {
    std::uint32_t value = 0;
    for (unsigned shift = 0; shift < 32; shift += 4) {
        value |= read(4) << shift;
        if (!readFlag()) {
            return value;
        }
    }

    throwDamaged();
}

void BitReader::throwDamaged() {
    throw Failure::makeError(Failure::Code::BadData, "The state packet is damaged or comes from an app that describes its objects another way.");
}

} // namespace haylen::net
