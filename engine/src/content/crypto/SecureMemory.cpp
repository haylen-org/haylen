#include "haylen/content/SecureMemory.hpp"

#include <monocypher.h>

namespace haylen::content {

void SecureMemory::wipe(std::span<std::uint8_t> bytes) noexcept {
    crypto_wipe(bytes.data(), bytes.size());
}

bool SecureMemory::isEqual(std::span<const std::uint8_t, 16> value, std::span<const std::uint8_t, 16> other) noexcept {
    return crypto_verify16(value.data(), other.data()) == 0;
}

bool SecureMemory::isEqual(std::span<const std::uint8_t, 32> value, std::span<const std::uint8_t, 32> other) noexcept {
    return crypto_verify32(value.data(), other.data()) == 0;
}

} // namespace haylen::content
