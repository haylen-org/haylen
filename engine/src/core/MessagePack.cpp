#include "haylen/core/MessagePack.hpp"

#include <algorithm>
#include <stdexcept>

#include "haylen/core/MessagePackReader.hpp"

namespace haylen::core {

// The containers that are still open each wait for the count of items they have left, and a container with items is one level more.
void MessagePack::validate(std::span<const std::byte> bytes) {
    MessagePackReader reader(bytes);
    std::vector<std::uint64_t> pending;
    std::uint64_t expected = 1;
    while (expected > 0 || !pending.empty()) {
        if (expected == 0) {
            expected = pending.back();
            pending.pop_back();
            continue;
        }

        --expected;
        const MessagePackReader::Value value = reader.read();
        if (value.kind != MessagePackReader::Kind::Array && value.kind != MessagePackReader::Kind::Map) {
            continue;
        }

        if (pending.size() >= kMaxDepth) {
            throw std::invalid_argument("The bytes are not valid MessagePack: it nests deeper than 128 levels.");
        }

        const std::uint64_t items = value.kind == MessagePackReader::Kind::Map ? std::uint64_t{value.count} * 2 : value.count;
        if (items == 0) {
            continue;
        }

        pending.push_back(expected);
        expected = items;
    }

    if (!reader.isAtEnd()) {
        throw std::invalid_argument("The bytes are not valid MessagePack: bytes follow its value.");
    }
}

Json MessagePack::decode(std::span<const std::byte> bytes) {
    validate(bytes);
    const auto* first = reinterpret_cast<const std::uint8_t*>(bytes.data());
    try {
        return Json::from_msgpack(first, first + bytes.size(), true, true);
    } catch (const Json::exception&) {
        throw std::invalid_argument("The bytes are not valid MessagePack: a map in them has a key that is not a text, or a text in them is not valid UTF-8.");
    }
}

// Only containers count as levels, as they do when a message is decoded.
bool MessagePack::isTooDeep(const Json& value, std::size_t depth) noexcept {
    if (!value.is_structured()) {
        return false;
    }

    if (depth > kMaxDepth) {
        return true;
    }

    for (const Json& element : value) {
        if (isTooDeep(element, depth + 1)) {
            return true;
        }
    }

    return false;
}

std::vector<std::byte> MessagePack::encode(const Json& value) {
    if (isTooDeep(value, 1)) {
        throw std::invalid_argument("The value cannot be encoded as MessagePack: it nests deeper than 128 levels.");
    }

    const std::vector<std::uint8_t> encoded = Json::to_msgpack(value);
    std::vector<std::byte> bytes(encoded.size());
    std::transform(encoded.begin(), encoded.end(), bytes.begin(), [](std::uint8_t byte) { return static_cast<std::byte>(byte); });
    return bytes;
}

} // namespace haylen::core
