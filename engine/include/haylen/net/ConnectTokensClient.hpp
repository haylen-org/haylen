// The command "haylen engine contract" generates this file from `engine/contract/net.json`, and the digest of the rest of the file is `c8959689d7c6677c2b48babe1336a0be4b185ced37270c846be9404d065edda0`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNet.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/net/KeyPair.hpp"

namespace haylen::net {

// The client of the service `haylen.net.ConnectTokens`, which calls the table of its provider. The connect tokens of UDP sessions, which the backend of a game signs with its Ed25519 key to let one player join one server for a short time, and which a server with a `tokenKey` asks its clients for. A backend that runs the engine makes them here, and one in any other language writes the same bytes.
class ConnectTokensClient final {
  public:
    // What a token says.
    struct TokenOptions {
        static constexpr std::uint64_t kType = HAYLEN_NET_CONNECT_TOKENS_TOKEN_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.ConnectTokens.TokenOptions";

        std::string_view server{};
        double expiresIn{};
        std::span<const std::byte> data{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetConnectTokensTokenOptions toC(const TokenOptions& value) noexcept {
            HaylenNetConnectTokensTokenOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.server = haylen::core::ContractValues::toC(value.server);
            result.expiresIn = value.expiresIn;
            result.data = haylen::core::ContractValues::toC(value.data);
            return result;
        }
        [[nodiscard]] static TokenOptions fromC(const HaylenNetConnectTokensTokenOptions& value) noexcept {
            TokenOptions result;
            result.server = haylen::core::ContractValues::fromC(value.server);
            result.expiresIn = value.expiresIn;
            result.data = haylen::core::ContractValues::fromC(value.data);
            result.next = value.header.next;
            return result;
        }
    };

    // What a token says once its signature is checked.
    struct Claims {
        static constexpr std::uint64_t kType = HAYLEN_NET_CONNECT_TOKENS_CLAIMS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.net.ConnectTokens.Claims";

        std::string_view server{};
        std::int64_t expiresAt{};
        std::span<const std::byte> data{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenNetConnectTokensClaims toC(const Claims& value) noexcept {
            HaylenNetConnectTokensClaims result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.server = haylen::core::ContractValues::toC(value.server);
            result.expiresAt = value.expiresAt;
            result.data = haylen::core::ContractValues::toC(value.data);
            return result;
        }
        [[nodiscard]] static Claims fromC(const HaylenNetConnectTokensClaims& value) noexcept {
            Claims result;
            result.server = haylen::core::ContractValues::fromC(value.server);
            result.expiresAt = value.expiresAt;
            result.data = haylen::core::ContractValues::fromC(value.data);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.net.ConnectTokens";

    ConnectTokensClient() = default;
    explicit ConnectTokensClient(HaylenObject object) noexcept : table(static_cast<const HaylenNetConnectTokensTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] KeyPair makeKeyPair() const {
        HaylenNetKeyPair result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->makeKeyPair(self, &result, failure.getError());
        failure.check(code, kName, "makeKeyPair");
        return KeyPair::fromC(result);
    }

    [[nodiscard]] std::span<const std::byte> sign(std::span<const std::byte> secretKey, const ConnectTokensClient::TokenOptions& options) const {
        const HaylenNetConnectTokensTokenOptions optionsValue = ConnectTokensClient::TokenOptions::toC(options);
        HaylenBytes result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->sign(self, haylen::core::ContractValues::toC(secretKey), &optionsValue, &result, failure.getError());
        failure.check(code, kName, "sign");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] ConnectTokensClient::Claims verify(std::span<const std::byte> token, std::span<const std::byte> publicKey) const {
        HaylenNetConnectTokensClaims result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->verify(self, haylen::core::ContractValues::toC(token), haylen::core::ContractValues::toC(publicKey), &result, failure.getError());
        failure.check(code, kName, "verify");
        return ConnectTokensClient::Claims::fromC(result);
    }

  private:
    const HaylenNetConnectTokensTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::net
