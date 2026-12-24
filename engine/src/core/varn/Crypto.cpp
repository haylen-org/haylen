#include "haylen/core/Crypto.hpp"

#include "varn/crypto/CryptoPrimitives.h"

namespace haylen::core {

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

} // namespace haylen::core
