#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/EnumTable.hpp"

namespace haylen::core {

// The cryptography of an app: digests, authentication codes, random bytes, encryption, key derivation and passwords. Every function runs on any thread, throws `std::runtime_error` with the reason when it cannot answer and never logs what it was given. The encryption, RSA, the derived keys and the passwords throw a `ContractError` with `HAYLEN_RESULT_UNSUPPORTED` in a browser, whose build has none of them. The protected content of an app never uses it.
class Crypto final {
  public:
    enum class Algorithm : std::uint8_t {
        Sha1,
        Sha224,
        Sha256,
        Sha384,
        Sha512,
    };

    // The size of the key of `encrypt` and `decrypt`.
    static constexpr std::size_t kKeySize = 32;

    // Returns the bytes of a text without a copy, for the functions that take bytes.
    [[nodiscard]] static std::span<const std::uint8_t> toBytes(std::string_view text) noexcept;

    [[nodiscard]] static std::vector<std::uint8_t> digest(Algorithm algorithm, std::span<const std::uint8_t> data);

    // Returns the authentication code of HMAC, which only who holds the key can make for the data.
    [[nodiscard]] static std::vector<std::uint8_t> hmac(Algorithm algorithm, std::span<const std::uint8_t> key, std::span<const std::uint8_t> data);

    // Whether two values are the same, in a time that depends on their size alone, so nobody learns from the time how much of a code or a token they guessed.
    [[nodiscard]] static bool equals(std::span<const std::uint8_t> first, std::span<const std::uint8_t> second);

    // Returns bytes from the random source of the system, which nobody can predict, for keys, salts and tokens.
    [[nodiscard]] static std::vector<std::uint8_t> randomBytes(std::size_t count);

    // Encrypts the data with AES-256-GCM under a key of `kKeySize` bytes and a fresh random vector, which the answer starts with.
    [[nodiscard]] static std::vector<std::uint8_t> encrypt(std::span<const std::uint8_t> key, std::span<const std::uint8_t> data);

    // Returns what `encrypt` was given, and throws for another key and for data that anyone changed.
    [[nodiscard]] static std::vector<std::uint8_t> decrypt(std::span<const std::uint8_t> key, std::span<const std::uint8_t> encrypted);

    // Encrypts the data for the owner of an RSA key with OAEP, where the public key is a text in the PEM form.
    [[nodiscard]] static std::vector<std::uint8_t> rsaEncryptPublic(std::string_view publicKey, std::span<const std::uint8_t> data);

    // Derives a key of `size` bytes from a password with PBKDF2, which takes as long as the iterations ask, so it belongs on the task pool.
    [[nodiscard]] static std::vector<std::uint8_t> pbkdf2(Algorithm algorithm, std::string_view password, std::span<const std::uint8_t> salt, std::size_t iterations, std::size_t size);

    // Derives a key of `size` bytes from a key that is random already with HKDF, one for each `info`.
    [[nodiscard]] static std::vector<std::uint8_t> hkdf(Algorithm algorithm, std::span<const std::uint8_t> key, std::span<const std::uint8_t> salt, std::span<const std::uint8_t> info, std::size_t size);

    // Returns the text to store for a password, its scrypt hash with a fresh salt and the costs in it. Hashing and checking take a while by design, so both belong on the task pool.
    [[nodiscard]] static std::string hashPassword(std::string_view password);
    [[nodiscard]] static bool verifyPassword(std::string_view password, std::string_view stored);

  private:
    // Throws the reason why a function does not work on a platform without a library of cryptography.
    [[noreturn]] static void refuse(std::string_view function);
    [[nodiscard]] static std::string_view toText(std::span<const std::uint8_t> bytes) noexcept;
    [[nodiscard]] static std::vector<std::uint8_t> copy(std::string_view bytes);
};

template <> struct EnumNames<Crypto::Algorithm> : EnumTable<Crypto::Algorithm> {
    static constexpr std::array<Entry, 5> kNames{{{"sha1", Value::Sha1}, {"sha224", Value::Sha224}, {"sha256", Value::Sha256}, {"sha384", Value::Sha384}, {"sha512", Value::Sha512}}};
};

} // namespace haylen::core
