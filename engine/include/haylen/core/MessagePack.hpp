#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/core/Json.hpp"

namespace haylen::core {

// Encodes and decodes MessagePack, the binary form of JSON that servers of online games often frame their messages in, as JSON values. Decoding checks the whole message before it builds any value, so a message that ends early, holds bytes after its value, nests deeper than `kMaxDepth` or claims more items than its bytes hold fails at once. Binary values of MessagePack become binary JSON values, and an extension becomes a binary JSON value whose subtype is the byte of its type, which encodes back to the same extension. The timestamp of MessagePack, the extension of type -1, is checked like every value, so a broken one fails the decode, and its binary JSON value of subtype 255 reads and writes through `MessagePackTimestamp::fromJson` and `MessagePackTimestamp::toJson`. A decoder that builds values of its own, such as the one of the Lua API, reads the message with `MessagePackReader` and writes one with `MessagePackWriter` instead. Every method runs on any thread, which lets apps decode large messages off the frame thread.
class MessagePack final {
  public:
    static constexpr std::size_t kMaxDepth = 128;

    // Throws `std::invalid_argument` with `The bytes are not valid MessagePack: <reason>.`.
    [[nodiscard]] static Json decode(std::span<const std::byte> bytes);

    // Walks the structure of a message without recursion and throws like `decode` when it is not one valid value, so a decoder of its own builds nothing of a broken message.
    static void validate(std::span<const std::byte> bytes);

    // Throws `std::invalid_argument` with `The value cannot be encoded as MessagePack: <reason>.` for a value nested deeper than `kMaxDepth`.
    [[nodiscard]] static std::vector<std::byte> encode(const Json& value);

  private:
    [[nodiscard]] static bool isTooDeep(const Json& value, std::size_t depth) noexcept;
};

} // namespace haylen::core
