#include "haylen/core/Crypto.hpp"

#include <format>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"

namespace haylen::core {

// A platform whose build carries no library of cryptography, such as the page of a browser, has the digests, the authentication codes and the random bytes alone.
std::vector<std::uint8_t> Crypto::encrypt(std::span<const std::uint8_t>, std::span<const std::uint8_t>) {
    refuse("encrypt");
}

std::vector<std::uint8_t> Crypto::decrypt(std::span<const std::uint8_t>, std::span<const std::uint8_t>) {
    refuse("decrypt");
}

std::vector<std::uint8_t> Crypto::rsaEncryptPublic(std::string_view, std::span<const std::uint8_t>) {
    refuse("rsaEncryptPublic");
}

std::vector<std::uint8_t> Crypto::pbkdf2(Algorithm, std::string_view, std::span<const std::uint8_t>, std::size_t, std::size_t) {
    refuse("pbkdf2");
}

std::vector<std::uint8_t> Crypto::hkdf(Algorithm, std::span<const std::uint8_t>, std::span<const std::uint8_t>, std::span<const std::uint8_t>, std::size_t) {
    refuse("hkdf");
}

std::string Crypto::hashPassword(std::string_view) {
    refuse("hashPassword");
}

bool Crypto::verifyPassword(std::string_view, std::string_view) {
    refuse("verifyPassword");
}

void Crypto::refuse(std::string_view function) {
    throw ContractError(HAYLEN_RESULT_UNSUPPORTED, std::format("The function \"Crypto::{}\" does not work on this platform. Haylen has no encryption, RSA, derived keys or passwords here, as in every browser. Do this part on a server.", function));
}

} // namespace haylen::core
