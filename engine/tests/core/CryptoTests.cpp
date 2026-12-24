#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <numeric>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Crypto.hpp"
#include "haylen/core/Hex.hpp"

namespace haylen::core {

// The published test vectors show that every algorithm and every argument reaches the right place.
TEST(CryptoTest, DigestsWithEveryAlgorithm) {
    const std::array<std::pair<Crypto::Algorithm, std::string_view>, 5> digests{{
        {Crypto::Algorithm::Sha1, "a9993e364706816aba3e25717850c26c9cd0d89d"},
        {Crypto::Algorithm::Sha224, "23097d223405d8228642a477bda255b32aadbce4bda0b3f7e36c9da7"},
        {Crypto::Algorithm::Sha256, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"},
        {Crypto::Algorithm::Sha384, "cb00753f45a35e8bb5a03d699ac65007272c32ab0eded1631a8b605a43ff5bed8086072ba1e7cc2358baeca134c825a7"},
        {Crypto::Algorithm::Sha512, "ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f"},
    }};
    for (const auto& [algorithm, expected] : digests) {
        EXPECT_EQ(Hex::encode(Crypto::digest(algorithm, Crypto::toBytes("abc"))), expected);
    }
}

TEST(CryptoTest, MakesCodesAndKeysFromTheirArguments) {
    const std::vector<std::uint8_t> code = Crypto::hmac(Crypto::Algorithm::Sha256, Crypto::toBytes("Jefe"), Crypto::toBytes("what do ya want for nothing?"));
    EXPECT_EQ(Hex::encode(code), "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843");

    const std::vector<std::uint8_t> fromPassword = Crypto::pbkdf2(Crypto::Algorithm::Sha512, "password", Crypto::toBytes("salt"), 2, 16);
    EXPECT_EQ(Hex::encode(fromPassword), "e1d9c16aa681708a45f5c7c4e215ceb6");

    const std::vector<std::uint8_t> key(22, 0x0B);
    std::vector<std::uint8_t> salt(13);
    std::iota(salt.begin(), salt.end(), std::uint8_t{0x00});
    std::vector<std::uint8_t> info(10);
    std::iota(info.begin(), info.end(), std::uint8_t{0xF0});
    EXPECT_EQ(Hex::encode(Crypto::hkdf(Crypto::Algorithm::Sha256, key, salt, info, 42)), "3cb25f25faacd57a90434f64d0362f2a2d2d0a90cf1a5a4c5db02d56ecc4c5bf34007208d5b887185865");
}

TEST(CryptoTest, ComparesEveryByteOfACode) {
    const std::vector<std::uint8_t> code{1, 0, 2, 3};
    EXPECT_TRUE(Crypto::equals(code, std::vector<std::uint8_t>{1, 0, 2, 3}));
    EXPECT_FALSE(Crypto::equals(code, std::vector<std::uint8_t>{1, 0, 2, 4}));
    EXPECT_FALSE(Crypto::equals(code, std::span(code).first(3)));
}

TEST(CryptoTest, OpensOnlyWhatItsKeyEncryptedAndNobodyChanged) {
    const std::vector<std::uint8_t> key = Crypto::randomBytes(Crypto::kKeySize);
    const std::span<const std::uint8_t> secret = Crypto::toBytes("Meet at the lighthouse.");
    std::vector<std::uint8_t> encrypted = Crypto::encrypt(key, secret);
    EXPECT_EQ(Crypto::decrypt(key, encrypted), std::vector<std::uint8_t>(secret.begin(), secret.end()));
    EXPECT_NE(Crypto::encrypt(key, secret), encrypted);

    EXPECT_THROW(static_cast<void>(Crypto::decrypt(Crypto::randomBytes(Crypto::kKeySize), encrypted)), std::runtime_error);
    encrypted.back() ^= 1U;
    EXPECT_THROW(static_cast<void>(Crypto::decrypt(key, encrypted)), std::runtime_error);
    EXPECT_THROW(static_cast<void>(Crypto::encrypt(Crypto::toBytes("short"), secret)), std::runtime_error);
}

TEST(CryptoTest, ChecksAPasswordAgainstItsStoredHash) {
    const std::string stored = Crypto::hashPassword("lantern");
    EXPECT_TRUE(Crypto::verifyPassword("lantern", stored));
    EXPECT_FALSE(Crypto::verifyPassword("Lantern", stored));
    EXPECT_NE(Crypto::hashPassword("lantern"), stored);
}

} // namespace haylen::core
