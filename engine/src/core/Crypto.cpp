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

std::vector<std::uint8_t> Crypto::randomBytes(std::size_t count) {
    return copy(varn::crypto::CryptoPrimitives::randomBytes(count));
}

std::vector<std::uint8_t> Crypto::encrypt(std::span<const std::uint8_t> key, std::span<const std::uint8_t> data) {
    return copy(varn::crypto::CryptoPrimitives::aesGcmEncrypt(toText(key), toText(data)));
}

std::vector<std::uint8_t> Crypto::decrypt(std::span<const std::uint8_t> key, std::span<const std::uint8_t> encrypted) {
    return copy(varn::crypto::CryptoPrimitives::aesGcmDecrypt(toText(key), toText(encrypted)));
}

std::vector<std::uint8_t> Crypto::rsaEncryptPublic(std::string_view publicKey, std::span<const std::uint8_t> data) {
    return copy(varn::crypto::CryptoPrimitives::rsaEncryptPublic(publicKey, toText(data)));
}

std::vector<std::uint8_t> Crypto::pbkdf2(Algorithm algorithm, std::string_view password, std::span<const std::uint8_t> salt, std::size_t iterations, std::size_t size) {
    return copy(varn::crypto::CryptoPrimitives::pbkdf2(password, toText(salt), iterations, size, EnumNames<Algorithm>::name(algorithm)));
}

std::vector<std::uint8_t> Crypto::hkdf(Algorithm algorithm, std::span<const std::uint8_t> key, std::span<const std::uint8_t> salt, std::span<const std::uint8_t> info, std::size_t size) {
    return copy(varn::crypto::CryptoPrimitives::hkdf(toText(key), toText(salt), toText(info), size, EnumNames<Algorithm>::name(algorithm)));
}

std::string Crypto::hashPassword(std::string_view password) {
    return varn::crypto::CryptoPrimitives::hashPassword(password);
}

bool Crypto::verifyPassword(std::string_view password, std::string_view stored) {
    return varn::crypto::CryptoPrimitives::verifyPassword(password, stored);
}

std::string_view Crypto::toText(std::span<const std::uint8_t> bytes) noexcept {
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

std::vector<std::uint8_t> Crypto::copy(std::string_view bytes) {
    const std::span<const std::uint8_t> view = toBytes(bytes);
    return {view.begin(), view.end()};
}

} // namespace haylen::core
