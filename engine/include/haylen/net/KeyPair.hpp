// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `8a1ec5bbc02c4e450419d0c467f433eddd86ff9e5f9660387e39bc9b63dabddc`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNet.h"
#include "haylen/core/ContractValues.hpp"

namespace haylen::net {

// A secret key with its public key.
struct KeyPair {
    static constexpr std::uint64_t kType = HAYLEN_NET_KEY_PAIR_TYPE;
    static constexpr std::string_view kTypeName = "haylen.net.KeyPair";

    std::span<const std::byte> secretKey{};
    std::span<const std::byte> publicKey{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenNetKeyPair toC(const KeyPair& value) noexcept {
        HaylenNetKeyPair result{};
        result.header.type = kType;
        result.header.next = value.next;
        result.secretKey = haylen::core::ContractValues::toC(value.secretKey);
        result.publicKey = haylen::core::ContractValues::toC(value.publicKey);
        return result;
    }
    [[nodiscard]] static KeyPair fromC(const HaylenNetKeyPair& value) noexcept {
        KeyPair result;
        result.secretKey = haylen::core::ContractValues::fromC(value.secretKey);
        result.publicKey = haylen::core::ContractValues::fromC(value.publicKey);
        result.next = value.header.next;
        return result;
    }
};

} // namespace haylen::net
