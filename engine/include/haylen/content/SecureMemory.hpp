#pragma once

#include <cstdint>
#include <span>

namespace haylen::content {

// The memory that holds secrets, such as keys and content that an app ships encrypted.
class SecureMemory final {
  public:
    SecureMemory() = delete;

    // Overwrites the bytes with zeros in a write that the compiler never leaves out, even when nothing reads them again.
    static void wipe(std::span<std::uint8_t> bytes) noexcept;

    // Compares two values of 16 or of 32 bytes in a time that does not depend on where they differ.
    [[nodiscard]] static bool isEqual(std::span<const std::uint8_t, 16> value, std::span<const std::uint8_t, 16> other) noexcept;
    [[nodiscard]] static bool isEqual(std::span<const std::uint8_t, 32> value, std::span<const std::uint8_t, 32> other) noexcept;
};

} // namespace haylen::content
