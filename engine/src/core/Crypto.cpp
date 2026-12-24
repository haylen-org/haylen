#include "haylen/core/Crypto.hpp"

#include "varn/crypto/CryptoPrimitives.h"

namespace haylen::core {

std::span<const std::uint8_t> Crypto::toBytes(std::string_view text) noexcept {
    return {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
}

std::vector<std::uint8_t> Crypto::digest(Algorithm algorithm, std::span<const std::uint8_t> data) {
    return copy(varn::crypto::CryptoPrimitives::digest(EnumNames<Algorithm>::name(algorithm), toText(data), false));
}

std::vector<std::uint8_t> Crypto::hmac(Algorithm algorithm, std::span<const std::uint8_t> key, std::span<const std::uint8_t> data) {
    return copy(varn::crypto::CryptoPrimitives::hmac(EnumNames<Algorithm>::name(algorithm), toText(key), toText(data), false));
}

bool Crypto::equals(std::span<const std::uint8_t> first, std::span<const std::uint8_t> second) {
    return varn::crypto::CryptoPrimitives::equals(toText(first), toText(second));
}

std::vector<std::uint8_t> Crypto::randomBytes(std::size_t count) {
    return copy(varn::crypto::CryptoPrimitives::randomBytes(count));
}

std::string_view Crypto::toText(std::span<const std::uint8_t> bytes) noexcept {
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

std::vector<std::uint8_t> Crypto::copy(std::string_view bytes) {
    const std::span<const std::uint8_t> view = toBytes(bytes);
    return {view.begin(), view.end()};
}

} // namespace haylen::core
