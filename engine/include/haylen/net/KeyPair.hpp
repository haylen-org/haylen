// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `4cd916fea1c5067f04f136fe82ce25a7bcfa314d4993c096d4a621865a61d983`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNet.h"
#include "haylen/core/ContractValues.hpp"

namespace haylen::net {

// A secret key with its public key.
struct KeyPair {
    std::span<const std::byte> secretKey{};
    std::span<const std::byte> publicKey{};
    const HaylenStruct* next = nullptr;

    [[nodiscard]] static HaylenNetKeyPair toC(const KeyPair& value) noexcept {
        HaylenNetKeyPair result{};
        result.header.type = HAYLEN_NET_KEY_PAIR_TYPE;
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
