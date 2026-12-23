#pragma once

#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "haylen/core/Json.hpp"

namespace haylen::core {

// The timestamp of MessagePack, the extension of type -1 that the specification of MessagePack gives an instant in time: the seconds since the start of 1970 in UTC, which may be negative, and the nanoseconds within the second. It travels in the shortest of the three forms of the specification that holds it, 4 bytes for whole seconds from 0 to 4294967295, 8 bytes for seconds from 0 to 17179869183 with nanoseconds, and 12 bytes for every other instant. Timestamps order by their seconds and then their nanoseconds.
class MessagePackTimestamp final {
  public:
    static constexpr std::int8_t kType = -1;
    static constexpr std::uint32_t kMaxNanoseconds = 999999999;

    // The JSON form of a timestamp, which `MessagePack::decode` gives it like any extension: a binary JSON value whose subtype is the byte of its type.
    static constexpr std::uint8_t kJsonSubtype = 0xFF;

    // Throws `std::invalid_argument` for nanoseconds above 999999999.
    explicit MessagePackTimestamp(std::int64_t secondsSinceEpoch = 0, std::uint32_t nanosecondsOfSecond = 0);

    // Throws `std::invalid_argument` for nanoseconds outside 0 to 999999999, which a caller with a wider integer checks before it makes a timestamp.
    static void checkNanoseconds(std::int64_t value);

    // Reads the bytes of an extension of type -1. Throws `std::invalid_argument` with `The bytes are not valid MessagePack: <reason>.` for bytes of another size than the three forms and for nanoseconds above 999999999.
    [[nodiscard]] static MessagePackTimestamp read(std::span<const std::byte> data);

    // Reads the binary JSON value of a timestamp, or answers none for any other value. Throws like `read` for a binary value of the subtype of a timestamp that holds no timestamp.
    [[nodiscard]] static std::optional<MessagePackTimestamp> fromJson(const Json& value);

    // Writes the shortest form into the storage and returns the bytes it took.
    [[nodiscard]] std::span<const std::byte> write(std::array<std::byte, 12>& storage) const noexcept;

    [[nodiscard]] Json toJson() const;

    [[nodiscard]] std::int64_t getSeconds() const noexcept {
        return seconds;
    }
    [[nodiscard]] std::uint32_t getNanoseconds() const noexcept {
        return nanoseconds;
    }

    friend bool operator==(const MessagePackTimestamp&, const MessagePackTimestamp&) = default;
    friend std::strong_ordering operator<=>(const MessagePackTimestamp&, const MessagePackTimestamp&) = default;

  private:
    // The largest seconds of the form of 8 bytes, which holds them in 34 bits.
    static constexpr std::int64_t kMaxSeconds64 = (std::int64_t{1} << 34) - 1;

    static void put(std::array<std::byte, 12>& storage, std::size_t offset, std::uint64_t value, std::size_t width) noexcept;

    std::int64_t seconds = 0;
    std::uint32_t nanoseconds = 0;
};

} // namespace haylen::core
